# Encoder Interface DAL Requirements

## 1. 개요 (Overview)
본 문서는 서보 드라이브의 핵심 피드백 장치인 인코더(Encoder) 모듈의 Driver Abstraction Layer (DAL) 구현 및 단위 테스트를 위한 하드웨어 Mock 모듈 개발의 요구사항을 정의한다.
실제 하드웨어(QEI 타이머 레지스터 또는 SSI/BISS-C 등 절대치 인코더 통신) 없이 PC 환경에서 엔코더 펄스(Pulse/Count) 값을 모의하여 물리적인 위치(Position in Radian) 및 속도(Velocity in Rad/s)로 정밀 스케일링 및 디지털 필터링을 수행하고, 단선 및 통신 결함 등 인코더 폴트 진단을 완벽하게 검증하는 것을 목표로 한다.

## 2. 기능 요구사항 (Functional Requirements)

### 2.1 인터페이스 규격 준수 및 호환성
- `controller.c`와의 원활한 결합을 위해 `encoder_t` 구조체 형식을 엄격히 준수한다.
- `controller.c`에서 피드백 취득을 위해 직접 호출하는 다음 API를 구현해야 한다.
  - `encoder_get_data(encoder_t* pEncoder, float* pPosRad, float* pVelRadSec)`: 스케일링 및 LPF 필터링이 완료된 최종 라디안 위치와 각속도(rad/s) 피드백 값을 취득한다.
- `encoder.h`에 인코더 DAL 핵심 함수 및 상태 관련 API를 제공한다.
  - `Encoder_Reset`: 인코더 구조체의 내부 상태 변수들을 안전하게 기본값으로 초기화/리셋한다.
  - 개별 설정 API (`Encoder_ConfigureType`, `Encoder_ConfigureResolution`, `Encoder_ConfigureFilter`, `Encoder_ConfigureLimits`): 모노리식 초기화 대신 각 설정 변수를 개별적으로 구성하여 유연성을 극대화한다.
  - 하드웨어 초기화는 자식 클래스(구체적인 드라이버)에서 구현한 `init` 함수 포인터를 통해 수행된다.
  - `Encoder_Update`: 주기적으로 호출되어 Raw 펄스 카운트를 취득하고, 이전 주기 값을 기반으로 다회전(Multi-turn) 누적 위치와 각속도를 연산하며 필터링 및 폴트 감지 로직을 갱신한다.
  - `Encoder_GetState`: 현재 인코더의 에러/폴트 상태를 반환한다.
  - `Encoder_SetHoming`: 원점 복귀(Homing)를 설정하고 위치 값을 초기화한다.

### 2.2 설정값 및 알고리즘 동적 주입 (Configuration Injection)
- 하드웨어에 종속적인 인코더 관련 변수 및 계수들은 `encoder_t` 구조체 내에 설정 데이터로 동적 초기화 가능해야 한다.
  - `type`: 인코더 유형 (싱글턴 `ENCODER_TYPE_SINGLETURN`, 멀티턴 `ENCODER_TYPE_MULTITURN`, 결합형 `ENCODER_TYPE_COMBINED`)
  - `singleTurnBits`: 싱글턴 해상도 비트 수 (e.g. 17-bit)
  - `multiTurnBits`: 멀티턴 해상도 비트 수 (e.g. 16-bit)
  - `pulsePerRev` (PPR): `1U << singleTurnBits` 공식을 사용해 초기화 시 동적으로 자동 설정되는 1회전당 펄스 수
  - `lpfAlpha`: 속도 계산 값의 노이즈 저감을 위한 LPF(Low-Pass Filter) 시상수 계수 (0.0 ~ 1.0)
  - `limitMaxSpeedRadSec`: 최대 안전 각속도 한계치 (초과 시 OSP 보호 동작)
  - `pInstance`: 하드웨어 종속 포인터 (e.g. QEI Timer 핸들러 포인터)

### 2.3 싱글턴, 멀티턴 및 결합형(Combined) 피드백 제어 분기
- **싱글턴(Single-turn) 모드**: 0 ~ PPR-1 범위에서 랩어라운드(Wrap-around)가 발생하므로, 소프트웨어적으로 상/하한 임계값(PPR/2 기준)을 판정해 누적 펄스 카운트를 계산하는 보정 로직을 포함해야 한다.
- **멀티턴(Multi-turn) 모드**: 하드웨어 자체 또는 absolute 통신에서 직접 누적 데이터(다회전)를 제공하므로, 보정 연산 없이 원시 취득된 펄스 데이터를 즉각 누적 상태에 동기화한다.
- **결합형(Combined) 모드**: BISS-C/SSI 등 절대치 인코더의 특성을 살려 회전수(Multi-turn count)와 1회전 내 펄스(rawPulse)를 프레임 내에서 동시에 수신하고, 상태 변수 `actualMultiTurnCount`에 실시간 회전수를 저장한다. 그리고 공식 `actualPositionPulse = (actualMultiTurnCount * pulsePerRev) + rawPulse`를 사용해 오차 없는 절대 누적 위치를 직접 연산한다.

### 2.3 에러 처리 및 보호 로직 (Error Handling & Protection)
- **OSP (Over-Speed Protection)**: 연산된 실시간 속도가 설정된 `limitMaxSpeedRadSec` 한계를 초과하면 `ENCODER_ERR_OVERSPEED` 상태로 진입하고 상태를 Fault로 마킹한다.
- **Signal Fault**: SPI/SSI Absolute 통신 실패나 펄스 카운터 언더플로우/오버플로우 레지스터 에러 발생 시 `ENCODER_ERR_SIGNAL`을 반환한다.
- **Null Guard**: 파라미터 또는 하위 레지스터 함수 포인터가 `NULL`일 때 역참조를 철저히 방지하여 `ENCODER_ERR_INVALID_PARAM`을 리턴하도록 예외 처리를 수행한다.

### 2.4 단위 테스트용 하드웨어 Mock (Hardware Mock for Unit Testing)
- `mocks/mock_encoder.h` 및 `mocks/mock_encoder.c` 구현.
- 전역 등록 함수 포인터 `fp_register_encoder`와 `fp_unregister_encoder`를 지원하여 테스트 프레임워크 환경에서 Mock 드라이버가 동작할 수 있도록 설계한다.
- Mock 드라이버를 통해 임의의 Raw Pulse 값 주입 및 펄스 변화량 주입을 지원하여 가상 속도/위치 스케일링, LPF 연산의 시계열 무결성, OSP 발생 조건 등을 PC 상에서 철저히 검증한다.

## 3. 비기능 요구사항 (Non-Functional Requirements)

### 3.1 독립성 및 재사용성
- 인코더 DAL 모듈은 임베디드 코딩 컨벤션 (`coding_convention.md`)에 정의된 명명 규칙(카멜 케이스, 물리 단위 접미사 필수 표기 - `Pulse`, `Rad`, `Rpm` 등)을 철저히 준수한다.
- 특정 칩 제조사(ST, TI, NXP 등)의 레지스터 구조에 독립적인 순수 C (C99 표준) 코드로 개발되어야 한다.

### 3.2 테스트 커버리지
- Google Test 및 Google Mock 기반 유닛 테스트를 구현하여 정상 위치/속도 스케일링 검증, 다회전 오버플로우/언더플로우 보정 테스트, 필터 수렴 테스트, 그리고 과속도 보호 락 진입 등의 예외 시나리오 검증률 100%를 달성한다.
