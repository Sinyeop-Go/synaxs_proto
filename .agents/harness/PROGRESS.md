# PROGRESS.md - Servo Simulator Digital Twin Upgrades

본 문서는 서보 드라이브 디지털 트윈 시뮬레이션 프로젝트의 구현 진행률 및 세션 간 연속성을 유지하기 위한 추적 로그입니다.

---

## 1. 프로젝트 진행률 요약

- **전체 진행률**: 35% (핵심 NVM/VDC/TEMP DAL 구현 완료 및 하네스/설계 사양 인프라 구축 완료)
- **목표 대비 현황**:
  - [x] Non-Volatile Memory (NVM) DAL 및 CRC 계산 보존 모듈 구현 (`feat-nvm-dal`)
  - [x] DC Link Voltage (VDC) DAL 스케일러 및 OVP/UVP 진단 모듈 구현 (`feat-vdc-dal`)
  - [x] Temperature (TEMP) DAL 비선형 변환 및 OTP/UTP 센서 진단 모듈 구현 (`feat-temp-dal`)
  - [x] 서보 시뮬레이터 5대 하위 시스템 하네스(Harness) 인프라 설계 완료 (`AGENTS.md`)
  - [ ] Encoder Interface DAL 구현 (`feat-encoder-dal`)
  - [ ] Gate Driver Interface DAL 구현 (`feat-gatedriver-dal`)
  - [ ] Current Sense Interface DAL 구현 (`feat-current-dal`)
  - [ ] CiA402 Drive FSM 및 상태 천이 구현 (`feat-cia402-fsm`)
  - [ ] Supervisor Protection & Interlock 안전 인터락 구현 (`feat-supervisor`)
  - [ ] System Safety Layer (SSL) 블랙박스 및 결함 로그 저장 매니저 (`feat-ssl-system`)
  - [ ] POSIX Pipe 기반 가상 UART Modbus RTU 스택 구현 (`feat-modbus-rtu`)
  - [ ] PMSM RK4 가상 물리 시뮬레이션 엔진 및 제어 루프 통합 (`feat-digital-twin-sim`)

---

## 2. 세부 기능 구현 상태 (Status Detail)

| Feature ID | 모듈명 | 진행 상태 | 의존성 | 검증 수단 및 마일스톤 |
| :--- | :--- | :--- | :--- | :--- |
| `feat-nvm-dal` | NVM DAL | **Done** | 없음 | [test_nvm.cpp](file:///home/sygo/workspace/sinaxis-proto/Tests/test_nvm.cpp) Google Test 통과 |
| `feat-vdc-dal` | VDC DAL | **Done** | 없음 | [test_vdc.cpp](file:///home/sygo/workspace/sinaxis-proto/Tests/test_vdc.cpp) Google Test 통과 |
| `feat-temp-dal` | TEMP DAL | **Done** | 없음 | [test_temp.cpp](file:///home/sygo/workspace/sinaxis-proto/Tests/test_temp.cpp) Google Test 통과 |
| `feat-encoder-dal` | Encoder DAL | **Todo** | 없음 | [test_encoder.cpp](file:///home/sygo/workspace/sinaxis-proto/Tests/test_encoder.cpp) 작성 예정 (TDD RED) |
| `feat-gatedriver-dal` | Gate Driver DAL | **Todo** | 없음 | `test_gatedriver.cpp` 작성 예정 (TDD RED) |
| `feat-current-dal` | Current DAL | **Todo** | 없음 | `test_current.cpp` 작성 예정 (TDD RED) |
| `feat-cia402-fsm` | CiA402 FSM | **Todo** | 없음 | `test_cia402.cpp` 작성 예정 (TDD RED) |
| `feat-supervisor` | Supervisor | **Todo** | `feat-vdc`, `feat-temp`, `feat-cia402` | `test_supervisor.cpp` 작성 예정 (TDD RED) |
| `feat-ssl-system` | SSL 안전 계층 | **Todo** | `feat-nvm`, `feat-supervisor` | `test_ssl.cpp` 작성 예정 (TDD RED) |
| `feat-modbus-rtu` | Modbus RTU | **Todo** | `feat-cia402`, `feat-ssl-system` | `test_modbus_rtu.cpp` POSIX Pipe TDD 검증 |
| `feat-digital-twin-sim` | 디지털 트윈 엔진 | **Todo** | `feat-encoder`, `feat-gatedriver`, `feat-current`, `feat-supervisor`, `feat-cia402` | PMSM RK4 및 FOC 캐스케이드 루프 통합 검증 |

---

## 3. 세션 작업 이력 (Handoff Logs)

### 세션: 2026-05-18 (인코더 요구사항 도출, 상세 설계 완료 및 개발 지침 보완)
- **수행 내용**:
  - **요구사항 정의 및 설계서 수립**: `docs/Requirements/encoder.md` 및 `docs/Design/encoder.md` 작성을 완료하여 싱글턴, 멀티턴, 그리고 이 둘을 결합한 "결합형(Combined)" 절대치 인코더 물리 변환 요구사항 및 알고리즘 수립 완료.
  - **디렉티브 및 규칙 보완**: `AGENTS.md`에 "선 설계 후 TDD(Design-First TDD)" 원칙을 강화 명시하고, Mock 드라이버는 C++ 클래스를 배제한 **순수 C 언어(`.h` 및 `.c`)**로만 구현하도록 엄격하게 제약 사항을 보완함.
  - **인코더 인터페이스 구조 고도화**: 결합형 데이터 수집을 수용하기 위해 `EncoderRawData_t` 패킷과 `readRaw` C 스타일 함수 포인터 설계 적용.
- **다음 태스크 (Next Steps)**:
  - **[TDD - RED Phase]**: `Tests/test_encoder.cpp`를 신규 작성하여 싱글턴 소프트웨어 랩어라운드, 멀티턴 누적 동기화, 결합형 절대 물리 변환, LPF 필터링 및 OSP(과속도) 진단 실패 테스트 케이스 구성.
  - **[Mock Driver - Pure C]**: `mocks/mock_encoder.h` 및 `mocks/mock_encoder.c`를 순수 C 언어로 작성하여 `encoder_t` 인젝션용 하드웨어 모의 모듈 개발.
  - **[TDD - GREEN Phase]**: `Control/encoder.h` 및 `Control/encoder.c` 소스를 C 코드로 완벽히 구현하여 모든 테스트가 통과하는 녹색 신호 확보.
