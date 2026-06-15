# GateDriver (gatedriver) DAL Requirements

## 1. 개요 (Overview)
본 문서는 서보 제어 인버터의 전원 스테이지(Power Stage)를 활성화/비활성화하고, 하드웨어 에러 상태를 실시간으로 감지하여 전동기와 전력 소자를 안전하게 보호하기 위한 GateDriver 모듈의 Driver Abstraction Layer (DAL) 구현 및 단위 테스트용 Mock 모듈 개발의 요구사항을 정의한다.
실제 하드웨어(MCU Break Input, GPIO 핀 등)의 복잡성을 배제하고, 함수 포인터 주입 방식을 사용하여 시뮬레이션 환경 및 타겟 보드 환경에서 동일한 코드로 이중 안전 보호 로직을 검증하는 것을 목표로 한다.

## 2. 기능 요구사항 (Functional Requirements)

### 2.1 인터페이스 규격 준수
- `gatedriver.h`에 정의될 `GateDriverInterface_t` 구조체의 인터페이스를 엄격히 준수한다.
  - `readFault`: 외부 하드웨어 Fault 입력 핀의 물리적 상태(Active High/Low)를 읽어온다.
  - `writeGateEnable`: 하드웨어 Gate Enable 핀(GPIO 등)에 Enable(High/Low) 또는 Disable 상태를 기록한다.
  - `writeFaultReset`: 하드웨어 Fault 상태를 해제하기 위한 리셋 핀(RST) 제어 로직을 수행한다.
  - `GateDriver_Update`: 주기적으로 호출되어 물리적 Fault 상태 감지, 소프트웨어 이중 차단 제어 및 상태 시스템 전이를 수행한다.
  - `GateDriver_Enable`: Gate Driver 출력을 활성화하여 스위칭 소자가 구동 가능하도록 설정한다.
  - `GateDriver_Disable`: Gate Driver 출력을 즉시 차단(Disable)하여 인버터 스위칭을 안전하게 중지한다.
  - `GateDriver_ClearFault`: Latch된 Fault 상태를 해제하고, 하드웨어 리셋 핀에 Clear 펄스 신호를 보낸다.
  - `GateDriver_GetState`: 현재 GateDriver의 에러 및 동작 상태를 반환한다.
  - `writeDuty`: 3상 PWM 듀티(`PwmDuty_t`, 0.0~1.0)를 출력단으로 전달한다(시뮬=ROS publish, 실제=벤더 PWM HAL).
  - `GateDriver_SetDuty`: 드라이브 코어의 SVPWM 출력을 출력단으로 인가하는 공통 API. Fault 래치 시 0 듀티 강제.

### 2.2 이중 안전 보호 메커니즘 (Double-Safety Mechanism)
- **하드웨어 셧다운 연동**: MCU의 Advanced Timer(Break Input) 등에 의해 하드웨어적으로 즉시 PWM이 차단되는 것과 별개로, DAL 상태 모니터링을 통해 즉시 인지해야 한다.
- **소프트웨어 중복 차단**: `GateDriver_Update()` 주기 제어 루프에서 물리적 Fault 상태가 감지되면, 소프트웨어적으로 즉시 `writeGateEnable` 함수 포인터를 통해 Gate Disable 명령을 내려 이중 안전장치를 제공한다.

### 2.3 에러 처리 및 상태 래치 (Error Handling & Latch)
- **오류 래치 (Error Latch)**: 한 번 발생한 Fault 상태는 물리적 입력 핀의 상태가 정상(Normal)으로 돌아가더라도, 사용자가 명시적으로 `GateDriver_ClearFault()` API를 호출하기 전까지 `GATEDRIVER_RESULT_FAULT` 상태와 `Gate Disable` 상태를 완벽히 유지해야 한다.
- **초기 상태 안전성 (Fail-Safe on Initialization)**: 시스템 시동 및 드라이버 초기화 시 기본 상태는 안전을 위해 항상 **Gate Disable** 상태로 시작하여야 한다.
- **예외 처리 (Fail-Safe on Exception)**: 입력 파라미터가 `NULL`이거나 핵심 하드웨어 함수 포인터가 누락된 경우 즉시 에러를 반환하고, 안전을 최우선으로 하여 물리적인 `Gate Disable`을 수행해야 한다.

### 2.4 단위 테스트용 하드웨어 Mock (Hardware Mock for Unit Testing)
- `mocks/mock_gatedriver.h` 및 `mocks/mock_gatedriver.c`를 구현한다.
- Mock 모듈을 통해 임의로 물리적 Fault 입력 상태를 모의 주입하거나, 하드웨어 에러 상태를 모의하여 정상 동작, 소프트웨어 이중 차단 동작, Latch 해제 로직이 단위 테스트 환경에서 완벽히 검증될 수 있어야 한다.

## 3. 비기능 요구사항 (Non-Functional Requirements)

### 3.1 실시간성 및 비차단성 (Real-Time & Non-Blocking)
- `GateDriver_Update()` 및 모든 제어 API는 제어 주기 내에서 빠르게 실행 완료되어야 하며(O(1) 복잡도), 어떠한 형태의 지연(Blocking/Delay) 코드도 포함되어서는 안 된다.

### 3.2 아키텍처 독립성 및 재사용성
- GateDriver DAL 로직은 특정 MCU나 하드웨어 라이브러리(STM32 HAL 등)에 의존성이 없는 순수 C (C99 표준)로 작성되어야 한다.
- 입출력 논리 레벨(Active High / Active Low) 및 물리 핀 매핑은 드라이버 등록 단계에서 구성 구조체를 통해 유연하게 설정 가능해야 한다.

### 3.3 테스트 커버리지 및 신뢰성
- Google Test 프레임워크를 기반으로 Gate 정상 기동, Latch 상태 전이, 입력 검증 예외 처리 등 모든 가용 동작 패스에 대해 철저한 단위 테스트를 적용하여 기능의 무결성을 검증한다.

## 4. 의사결정 이력 (Decision Log)

### 4.1 제어 대상 및 기능 범위 확정
- **결정 사항**: GateDriver DAL의 범위를 **Option A(Gate Enable/Disable + Fault 모니터링 + Fault Clear/Reset)**로 한정함.
- **대안 항목**: Option B (하프 브릿지 U/V/W 스위치별 미세 제어 및 타이머/데드타임 레지스터 직접 제어 포함).
- **선택 이유**: 타이머 PWM 펄스 스위칭 및 데드타임 설정은 MCU Advanced Timer 하드웨어(PWM 드라이버)에 위임하는 것이 아키텍처 결합도를 낮추고 모듈의 재사용성(YAGNI 원칙)을 극대화하는 올바른 설계이기 때문.

### 4.2 Fault 시 Gate 차단 및 보호 메커니즘
- **결정 사항**: **하이브리드 방식 (하드웨어 즉각 차단 + 소프트웨어 이중 안전 차단)** 채택.
- **대안 항목**: 
  - 대안 1. 소프트웨어 폴링 단독 차단 방식 (주기 검사로만 차단하여 반응성 낮음).
  - 대안 2. 하드웨어 단독 차단 방식 (소프트웨어가 상태를 즉시 감지하여 상위 레벨에 알리기 어려움).
- **선택 이유**: MCU Timer Break Input 등을 통한 하드웨어 즉각 차단으로 소자 소손을 극적으로 막고, 소프트웨어 `GateDriver_Update()` 루프에서도 중복으로 Gate Disable 처리를 수행함으로써 초고신뢰성 모터 제어를 달성하기 위함.

### 4.4 PWM 듀티 출력 seam을 게이트드라이버에 통합 (ROS2 시뮬 트랙)
- **결정 사항**: 드라이브 코어의 SVPWM 출력(듀티)을 전달하는 격리 경계를 **별도 `DrivePort`/`PwmInterface_t` 모듈로 만들지 않고**, 기존 `GateDriverInterface_t`에 `writeDuty` 함수 포인터 + `GateDriver_SetDuty` API로 추가한다.
- **4.1과의 정합**: 4.1은 "PWM 펄스 스위칭/데드타임 생성"을 게이트드라이버 범위에서 제외하고 MCU 타이머에 위임한다는 결정이며, 본 결정은 그것을 유지한다. 추가되는 것은 **PWM 생성 로직이 아니라 "듀티 값 전달 seam"** 뿐이다 — 펄스 생성/데드타임은 여전히 벤더 타이머(실제) / 플랜트(시뮬)가 담당.
- **대안 항목**: (1) 별도 `DrivePort` C 격리 계층, (2) 별도 `PwmInterface_t` 모듈.
- **선택 이유**: 각 DAL이 이미 함수 포인터로 하드웨어를 격리하므로 그 위에 또 다른 격리 계층은 중복(YAGNI). 입력단(current/encoder/vdc)이 DAL seam을 쓰는 것과 **대칭**으로 출력단도 게이트드라이버라는 단일 "인버터 출력단" 추상화에 듀티 출력을 둔다. 추상화 경계는 물리 부품(타이머≠게이트드라이버 칩)이 아니라 **역할(출력단)** 단위로 긋는다 — 함수 포인터가 내부적으로 서로 다른 페리페럴(`writeDuty`→타이머 CCR, `writeGateEnable`→GPIO)에 바인딩되면 충분하다.
- **안전 정책**: `GateDriver_SetDuty`는 Fault 래치(`state == FAULT`) 상태에서 명령 듀티를 무시하고 0 듀티를 강제 출력 후 `GATEDRIVER_RESULT_FAULT`를 반환한다. 물리 Enable 인터록은 별개 경로(`GateDriver_Enable/Disable`) 및 바인딩/하드웨어가 담당.
- **단위 격리**: `PwmDuty_t`는 DAL 자체 타입으로 정의해 Control 계층의 `SVPWM_t`를 참조하지 않는다(DAL→Control 의존 역전 방지). SVPWM_t→PwmDuty_t 매핑은 드라이브 루프 오케스트레이터가 수행. 듀티→상전압(× Vdc) 등 **시뮬 전용 변환은 바인딩(mock/bridge) 계층에만 격리**한다.

### 4.3 오류 래치(Latch) 정책
- **결정 사항**: Fault 감지 시 물리 상태 정상화 여부와 무관하게 명시적인 **Clear API 호출 전까지 Fault 래치 강제**.
- **대안 항목**: 물리 상태가 복구되면 소프트웨어도 즉각 자동 복구(Auto-recovery).
- **선택 이유**: 모터 제어 도중 발생한 과전류/과열 등은 시스템의 치명적인 문제일 가능성이 크므로, 안전하게 시스템이 멈춘 상태를 유지하고 상위 제어기에서 명시적으로 오류 복구 조치를 취하게 만들어 2차 사고를 방지함.

