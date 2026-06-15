# Unit Test Report (GateDriver Module)

## 1. 개요 (Overview)
본 문서는 `sinaxis-proto` 프로젝트의 하드웨어 추상화 계층(DAL) 중 GateDriver(게이트드라이버) 모듈에 대한 TDD 기반 단위 테스트(Unit Test) 결과를 정리한 보고서입니다.
테스트는 Google Test 프레임워크를 기반으로 작성되었으며, 하드웨어 독립적인 인터페이스 및 이중 안전 차단 메커니즘, 오류 래치(Latch) 로직이 정상적으로 동작하는지 Memory-based Mock 객체(`mock_gatedriver`)를 활용하여 검증했습니다.

---

## 2. 테스트 환경 (Test Environment)
- **프레임워크**: Google Test (gtest)
- **빌드 시스템**: CMake / CTest
- **테스트 대상**:
  - `DAL/gatedriver/gatedriver.c`
- **Mock 객체**:
  - `mocks/mock_gatedriver.c` (물리 Fault 핀 및 Enable 제어 핀, RST 핀 제어 모의)

---

## 3. 단위 테스트 결과 요약 (Test Summary)

- **Total Tests**: 8
- **Passed**: 8 (100%)
- **Failed**: 0

모든 GateDriver 모듈 관련 단위 테스트가 정상적으로 빌드 및 통과되었습니다. (ROS2 시뮬 트랙 `feat-gatedriver-pwm`에서 PWM 듀티 출력 seam 3케이스 추가: 5 → 8)

---

## 4. 상세 테스트 항목 (Test Cases Details)

GateDriver 모듈은 전력단 인버터 스위칭을 관리하며, 하드웨어 Fault 감지 시의 하이브리드(이중 안전) 차단, Latch 및 복구, 그리고 예외적인 Null 포인터 방어 코드를 중점적으로 검증했습니다.

| 테스트 케이스 명 | 검증 목적 | 결과 |
| :--- | :--- | :--- |
| `InitializationSafety` | 초기화 상태에서 드라이버의 기본값이 안전하게 `Gate Disable` 상태(isGateEnabled == false)로 설정되고 상태 변수가 `GATEDRIVER_RESULT_OK`인지 확인 | **PASS** |
| `EnableAndDisable` | 정상적인 상황(Fault 무)에서 `GateDriver_Enable()` 및 `GateDriver_Disable()`이 실제 물리 핀 제어와 연동되며 논리 및 물리 상태를 정확히 변경하는지 검증 | **PASS** |
| `DoubleSafetyShutdown` | 구동 중 물리적 Fault 핀 감지 시, `GateDriver_Update()`에 의해 즉시 물리 출력을 차단(Disable)하고 `GATEDRIVER_RESULT_FAULT` 상태를 강제하며, 핀이 정상으로 돌아가도 상태가 풀리지 않는 Latch 동작 검증 | **PASS** |
| `FaultLatchAndClear` | Fault 발생 후 물리 원인이 해결되지 않았을 때의 Latch 해제 시도 차단과, 물리 원인 해결 후 `GateDriver_ClearFault()`를 통해 상태를 정상 복귀하고 물리 RST 핀 펄스 출력이 수행되는지 검증 | **PASS** |
| `NullParameterHandling` | `NULL` 포인터 유효성 검사 및 필수 핀 제어 함수 포인터 부재 시 즉시 안전 차단을 강제하고 `GATEDRIVER_RESULT_INVALID_PARAM`을 리턴하는 방어 코드의 안전성 검증 | **PASS** |
| `SetDutyForwardsWhenNotFault` | 정상 상태에서 `GateDriver_SetDuty()`가 명령 듀티(`PwmDuty_t`)를 바인딩 구현(`writeDuty`)으로 그대로 전달하는지 `Mock_GateDriver_GetLastDuty()`로 검증 | **PASS** |
| `SetDutyForcesZeroOnFault` | Fault 래치 상태에서 비-0 듀티 명령을 내려도 0 듀티가 강제 출력되고 `GATEDRIVER_RESULT_FAULT`가 반환되는 하드 안전 동작 검증 | **PASS** |
| `SetDutyNullHandling` | 인스턴스 `NULL` 또는 `writeDuty` 함수 포인터 부재 시 `GATEDRIVER_RESULT_INVALID_PARAM`을 리턴하는 방어 코드 검증 | **PASS** |

---

## 5. 결론 (Conclusion)
GateDriver 모듈은 의사결정 이력(Decision Log) 및 TDD 검증 시나리오를 100% 만족하였습니다.
소프트웨어 이중 안전 차단 메커니즘을 적용하여 하드웨어 차단 기능과의 완벽한 공조 체계를 구성하였으며, 물리 원인이 해결될 때만 명시적 리셋 API를 통해 래치를 풀 수 있도록 설계함으로써 인버터의 오동작을 미연에 방지하는 초고신뢰성 모터 보호 아키텍처를 구현하고 단위 테스트를 통해 그 유효성을 정량적으로 입증하였습니다.
