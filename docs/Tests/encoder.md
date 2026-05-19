# Unit Test Report (Encoder Module)

## 1. 개요 (Overview)
본 문서는 `sinaxis-proto` 프로젝트의 하드웨어 추상화 계층(DAL) 중 Encoder 모듈에 대한 TDD 기반 단위 테스트(Unit Test) 결과를 정리한 보고서입니다.
테스트는 Google Test 프레임워크를 기반으로 작성되었으며, 하드웨어 종속성을 제거하고 가상 테스트 시나리오를 구성하기 위해 Memory-based Mock 객체(`mock_encoder`)를 활용하여 검증을 수행했습니다.

---

## 2. 테스트 환경 (Test Environment)
- **프레임워크**: Google Test (gtest)
- **빌드 시스템**: CMake / CTest
- **테스트 대상**:
  - `DAL/encoder/encoder.c`
- **Mock 객체**:
  - `mocks/mock_encoder.c` (가상 로우 데이터 주입 및 강제 에러 시뮬레이션)

---

## 3. 단위 테스트 결과 요약 (Test Summary)

- **Total Tests**: 10
- **Passed**: 10 (100%)
- **Failed**: 0

모든 Encoder 모듈 관련 단위 테스트가 정상적으로 통과되었습니다.

---

## 4. 상세 테스트 항목 (Test Cases Details)

Encoder 모듈은 싱글턴(단회전 절대형), 멀티턴(다회전 절대형), 결합형(Combined) 모드에서 펄스-물리량(라디안, 속도) 변환, 디지털 필터링(LPF), 랩어라운드(Wrap-around) 보정, 과속 보호(OSP) 및 하드웨어 오류 대응 시나리오를 철저히 검증했습니다.

| 테스트 케이스 명 | 검증 목적 | 결과 |
| :--- | :--- | :--- |
| `NormalScalingOperation` | 입력 펄스 값과 분해능을 기반으로 정확한 위치[rad] 및 속도[rad/s] 변환 계산 검증 | **PASS** |
| `FilteringOperation` | 지정된 LPF 필터 계수(`lpfAlpha`)에 따라 속도 노이즈가 점진적으로 필터 추종하며 수렴되는지 검증 | **PASS** |
| `SingleturnWrapAroundForward` | 정방향 회전 시 단회전 절대치 경계(PPR) 돌파 시 랩어라운드가 적용되어 누적 위치가 유지되는지 검증 | **PASS** |
| `SingleturnWrapAroundReverse` | 역방향 회전 시 단회전 절대치 경계(0) 하향 돌파 시 랩어라운드가 적용되어 누적 위치가 유지되는지 검증 | **PASS** |
| `MultiturnMode` | 회전수(Turn)와 단회전(Singleturn) 값이 개별 분리된 엔코더 데이터 입력 시 누적 펄스 변환 및 속도 산출 검증 | **PASS** |
| `CombinedMode` | 32비트/64비트 정밀 복합형 로우 펄스 데이터 수신 시 단일 펄스 및 속도 연산 정확성 검증 | **PASS** |
| `OverSpeedProtection` | 속도가 제한치(`limitMaxSpeedRadSec`)를 초과할 시 `ENCODER_STATE_OVERSPEED` 상태 진입 및 안전 차단 상태 천이 검증 | **PASS** |
| `HardwareErrorHandling` | 드라이버 하드웨어 진단 오류 발생 시 모듈 상태가 즉각 하드웨어 에러(`ENCODER_STATE_HW_ERR`)로 천이되는지 검증 | **PASS** |
| `HomingSetup` | 원점 설정(`Encoder_SetHoming`) 시 현재 위치 오프셋 지정 및 랩어라운드 참조 유지 검증 | **PASS** |
| `NullPointerAndInvalidParameters` | 함수 파라미터가 `NULL`이거나 유효하지 않은 실행 주기 입력 시 오동작 방지 방어 코드 검증 | **PASS** |

---

## 5. 결론 (Conclusion)
Encoder 모듈은 요구사항 정의서와 아키텍처 설계를 100% 만족하도록 개발 및 검증되었습니다. 특히 모터 단회전 절대형 엔코더에서 발생하는 물리적 랩어라운드 시나리오와 다회전 절대형 엔코더 합성 연산, 과속 상황 시 시스템을 보호하기 위한 진단 상태 업데이트 루프가 오류 없이 작동함을 Mock 객체 및 자동화 검증 환경을 통해 입증하였습니다.
