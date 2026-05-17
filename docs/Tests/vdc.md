# Unit Test Report (VDC Module)

## 1. 개요 (Overview)
본 문서는 `sinaxis-proto` 프로젝트의 하드웨어 추상화 계층(DAL) 중 VDC(Voltage DC) 모듈에 대한 TDD 기반 단위 테스트(Unit Test) 결과를 정리한 보고서입니다. 
테스트는 Google Test 프레임워크를 기반으로 작성되었으며, 하드웨어 종속성을 제거하기 위해 Memory-based Mock 객체(`mock_vdc`)를 활용하여 검증을 수행했습니다.

---

## 2. 테스트 환경 (Test Environment)
- **프레임워크**: Google Test (gtest)
- **빌드 시스템**: CMake / CTest
- **테스트 대상**:
  - `DAL/vdc/vdc.c`
- **Mock 객체**:
  - `mocks/mock_vdc.c` (변수 기반 ADC 레지스터 모사)

---

## 3. 단위 테스트 결과 요약 (Test Summary)

- **Total Tests**: 6
- **Passed**: 6 (100%)
- **Failed**: 0

모든 VDC 모듈 관련 단위 테스트가 정상적으로 통과되었습니다.

---

## 4. 상세 테스트 항목 (Test Cases Details)

VDC 모듈은 모터 제어의 DC 링크 전압 입력을 모사하여, ADC 스케일링, 로우패스 필터(LPF), 보호 로직(OVP/UVP), 오류 핸들링 등을 중점적으로 검증했습니다.

| 테스트 케이스 명 | 검증 목적 | 결과 |
| :--- | :--- | :--- |
| `NormalScalingOperation` | ADC Raw 데이터와 Gain/Offset 값을 기반으로 정확한 전압[V] 스케일링 계산 검증 | **PASS** |
| `FilteringOperation` | 지정된 `lpfAlpha` (필터 계수)에 따라 이전 전압과 현재 전압 사이의 수렴 필터링 계산 검증 | **PASS** |
| `OverVoltageProtectionTrigger` | 연산된 전압이 설정된 `limitMaxVoltage`를 돌파할 때 `VDC_RESULT_OVP` 상태 전이 확인 | **PASS** |
| `UnderVoltageProtectionTrigger` | 연산된 전압이 설정된 `limitMinVoltage`에 미달할 때 `VDC_RESULT_UVP` 상태 전이 확인 | **PASS** |
| `HardwareError` | ADC 하드웨어단 오류(Mock에서 고의 발생) 시 상위 모듈로 에러를 전파하는지 검증 | **PASS** |
| `NullPointerHandling` | 업데이트 함수(`Vdc_Update`)에 `NULL` 파라미터 전달 시 안전하게 에러를 리턴하는지 예외 처리 확인 | **PASS** |

---

## 5. 결론 (Conclusion)
VDC 모듈은 설계 요구사항과 TDD 시나리오를 100% 충족하였습니다. 실제 하드웨어(ADC 등)의 연동 없이도 Mock 객체와 단위 테스트 환경을 통해 전압 스케일링, 디지털 필터링 및 과전압/저전압 보호 로직의 신뢰성을 완벽하게 검증하였습니다.
