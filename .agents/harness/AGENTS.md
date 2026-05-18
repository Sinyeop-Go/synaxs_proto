# AGENTS.md - Servo Simulator Digital Twin Harness Guidelines

본 프로젝트는 고신뢰성 임베디드 및 서보 제어 시스템을 위해 하드웨어 독립적인 아키텍처를 정의하고, 기능 안전과 모듈화를 극대화한 HAL/DAL(Hardware/Device Abstraction Layer) 아키텍처의 C/C++ 기반 프로토타입입니다.

이 규칙북은 에이전트가 코딩 작업 시 이탈하지 않고 일관된 품질을 낼 수 있도록 하는 **하네스(Harness) 인프라 통제 지침**입니다.

---

## 1. Startup Workflow

새 세션이나 작업을 시작할 때 에이전트는 무조건 다음 단계를 수행해야 합니다:
1. **규칙 숙지**: 이 파일(`AGENTS.md`)의 제약사항을 우선적으로 읽습니다.
2. **구현 사양 확인**: `docs/Requirements/` 디렉터리 내 요구사항 명세서를 숙지합니다.
3. **환경 초기화 및 테스트**: 터미널에서 `./init.sh`를 구동하여 기존 코드 빌드 가능성 및 Google Test 전체 통과 여부를 검증합니다.
4. **기능 리스트 체크**: `feature_list.json`에서 현재 진행 중인 태스크 및 다음 구현 대상의 의존성을 확인합니다.

---

## 2. 5대 하위 시스템 하네스 통제 규칙 (Harness Control Rules)

에이전트는 하네스의 5대 하위 시스템 규칙을 절대적으로 준수해야 하며, 이를 위반하여 소스 코드를 임의로 선구현하는 행동은 불허됩니다.

### ① Instructions (지침 및 규칙 제어)
*   **Design-First TDD 규칙 강제화 (설계 선행)**: 모든 신규 피처 구현 및 소스코드 변경 전에, 반드시 `docs/Requirements/` 및 `docs/Design/` 디렉터리 내에 요구사항 정의와 상세 설계를 먼저 작성하고 승인을 얻어야 합니다. 그 후 `Tests/` 디렉터리에 컴파일은 되나 무조건 실패하는 테스트(`RED`)를 작성하고 `./init.sh`를 구동하는 정석적 TDD 사이클을 진행합니다.
*   **순수 C 언어 Mock 드라이버 규칙**: 단위 테스트는 C++ 기반인 GoogleTest 프레임워크를 사용하더라도, `mocks/` 디렉터리에 작성되는 모든 Mock 드라이버와 HAL/DAL 소스코드는 반드시 **순수 C 언어(`.h` 및 `.c`)**로만 구현되어야 합니다. C++ 클래스나 모의 라이브러리를 배제하고 C 스타일 함수 포인터와 구조체를 활용하여 임베디드 대상의 이식성과 이종 링킹 호환성을 완벽히 보장합니다.
*   **방어적 프로그래밍 (Defensive Programming)**: 모든 제어 함수 도입부에 필수 파라미터 및 하위 드라이버 포인터의 `NULL` 검사를 최우선으로 진행하여 런타임 NullPointer 역참조를 예방합니다.
*   **물리 단위 접미사 필수 표기**: 단위 변환 오류 방지를 위해 변수명 끝에 단위를 표시합니다.
    *   `Cnt` / `Pulse`: 엔코더 카운트 / 펄스 (`actualPositionPulse`)
    *   `Deg`: 도 (`targetAngleDeg`)
    *   `Rad`: 라디안 (`velocityRad`)
    *   `Rpm`: 분당 회전수 (`actualVelocityRpm`)
    *   `Rps`: 초당 회전수 (`targetVelocityRps`)
    *   `Mm`: 밀리미터 (`linearPositionMm`)
    *   `Ma` / `A`: 암페어 (`cmdCurrentMa`)

### ② State (진행 상태 관리)
*   **feature_list.json의 실시간 동기화**:
    *   에이전트가 단독으로 코딩을 완료했거나 세션을 시작/종료할 때, `feature_list.json`의 진행 상태(`todo` $\rightarrow$ `in-progress` $\rightarrow$ `done`)를 정확히 갱신해야 합니다.
*   **PROGRESS.md 연속성 보장**:
    *   현재 설계 완료 상태, 구현 진척도 및 세션 Handoff 로그를 실시간으로 기록하여 에이전트의 세션 리셋 시 컨텍스트 유실을 원천 차단합니다.

### ③ Verification (검증 체계)
*   **자가 검증 통합 파이프라인 (`init.sh`)**:
    *   루트 폴더의 `./init.sh`가 전체 빌드 및 Google Test를 한 번에 빌드/실행하도록 구성합니다.
*   **POSIX Pipe UART Mock 검증 (Approach B)**:
    *   `pipe()` 시스템 콜로 모사된 가상 파일 디스크립터(FD)를 통해 Modbus RTU 송수신 프레임을 TDD 단위 테스트에서 완벽히 Mocking하고 바이트 스트림 자가 검증을 통과시켜야 합니다.

### ④ Scope (작업 범위 통제)
*   **단일 피처 원칙 (One Feature at a time)**:
    *   동시에 여러 개의 피처를 구현하지 않으며, `feature_list.json`에 정의된 피처들의 의존성 순으로 하나씩 종결합니다.
*   **DoD (Definition of Done)** 만족 필수 (아래 4항 참고).

### ⑤ Lifecycle (세션 관리 및 클린업)
*   **환경 초기화**:
    *   `init.sh`는 매번 기존 CMake 빌드 아티팩트를 클린업하고 신규 구성하여 캐시 오염에 의한 빌드 오류를 원천 차단합니다.
*   **리소스 소멸 가드**:
    *   Modbus pipe 및 파일 디스크립터가 테스트 종료 시점에 반드시 안전하게 `close()` 되도록 소멸 로직을 설계하고 자원을 해제해야 합니다.

---

## 3. 서보 드라이브 고도화 설계 아키텍처 규칙 (Architecture Rules)

### 3.1 16kHz 캐스케이드 루프 & SVPWM FOC
*   `control/` 하위에 적재될 Cascade 루프는 위치 $\rightarrow$ 속도 $\rightarrow$ 전류 순으로 연산 주기를 완전히 모의(RK4 물리 모터 결합)해야 합니다.
*   모든 제어기 변수는 `coding_convention.md` 구조에 따라 비례/적분 이득(`gainKp`/`gainKi`) 및 누적 오차(`integralErr`)를 구조체 내로 캡슐화합니다.

### 3.2 Modbus RTU over POSIX Pipe Mock (Approach B)
*   물리적 UART 핀을 직접 제어하지 않으므로, Linux `pipe()` API를 사용하여 `rxFd` / `txFd` 쌍을 모의합니다.
*   테스트 프로그램에서 `txFd`에 Modbus RTU 바이트 스트림을 쓰면, 슬레이브 FSM이 이를 `read()`하여 수신 완료 후 CiA402 FSM 레지스터를 업데이트합니다.

### 3.3 SSL (System Safety Layer) 진단 & 블랙박스
*   **동적 할당 배제**: 실시간 제어 환경의 메모리 누수 방지를 위해 모든 안전 로그는 고정 크기(Circular Buffer) 정적 버퍼를 사용합니다.
*   **NVM CRC-32 무결성 가드**: NVM 백업 시 결함 로그 이력의 CRC-32 체크섬을 함께 저장하고, 부팅 시 체크섬 불일치가 발견되면 즉시 System Fault 상태(`FAULT_NVM_CRC`)로 전이하고 안전 모드로 진입합니다.

---

## 4. Definition of Done (DoD)

태스크 혹은 기능은 다음 조건이 모두 충족되었을 때 비로소 '완료(Done)' 상태가 됩니다:
- [ ] 소스 코드 구현 및 리팩토링 완료
- [ ] 대응하는 Mock 드라이버 코드 업데이트 (`mocks/` 하위)
- [ ] 단위 테스트(`Tests/` 하위) 작성 완료
- [ ] `./init.sh`를 실행하여 빌드 및 테스트 통과 100% 검증
- [ ] 코딩 컨벤션 및 안전 지침(NULL 검사, 물리 단위 접미사) 100% 만족
- [ ] `feature_list.json` 및 `PROGRESS.md`에 완료 상태 기록 완료

---

## 5. End of Session

세션을 종료하거나 핸드오프하기 전에 에이전트는 다음 단계를 완료해야 합니다:
1. `PROGRESS.md` 파일에 현재 진행률, 작업 내용, 발견된 이슈, 다음 권장 태스크를 상세히 업데이트합니다.
2. `feature_list.json`에 반영된 기능들의 상태 및 증거 항목을 최신 정보로 변경합니다.
3. 리포지토리가 언제나 빌드 가능한 상태(Restartable)임을 확실히 합니다.
4. 작업 단위를 나누어 명확하고 상세한 메시지와 함께 Git 커밋을 생성합니다.
