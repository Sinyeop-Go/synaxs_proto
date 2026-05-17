# Unit Test Report (Temperature Module)

## 1. 개요 (Overview)
본 문서는 `sinaxis-proto` 프로젝트의 하드웨어 추상화 계층(DAL) 중 Temperature(온도) 모듈에 대한 TDD 기반 단위 테스트(Unit Test) 결과를 정리한 보고서입니다.
테스트는 Google Test 프레임워크를 기반으로 작성되었으며, 하드웨어 독립적인 인터페이스 및 주입식 비선형 스케일링 함수가 정상적으로 동작하는지 Memory-based Mock 객체(`mock_temp`)를 활용하여 검증했습니다.

---

## 2. 테스트 환경 (Test Environment)
- **프레임워크**: Google Test (gtest)
- **빌드 시스템**: CMake / CTest
- **테스트 대상**:
  - `DAL/temp/temp.c`
- **Mock 객체**:
  - `mocks/mock_temp.c` (Raw ADC 주입 및 모의 변환 로직 지원)

---

## 3. 단위 테스트 결과 요약 (Test Summary)

- **Total Tests**: 6
- **Passed**: 6 (100%)
- **Failed**: 0

모든 Temperature 모듈 관련 단위 테스트가 정상적으로 빌드 및 통과되었습니다.

---

## 4. 상세 테스트 항목 (Test Cases Details)

Temperature 모듈은 임베디드 장비(IPM, 모터 등)의 온도 센서 입력을 모사하여, 주입형 스케일링/비선형 온도 변환, 디지털 로우패스 필터(LPF), 과온/저온 보호 로직(OTP/UTP), 예외적인 Null 포인터 방어 코드를 중점적으로 검증했습니다.

| 테스트 케이스 명 | 검증 목적 | 결과 |
| :--- | :--- | :--- |
| `CustomConversionAndScaling` | 등록된 `convertRawToTemp` 변환 함수가 정상적으로 호출되며, 전달받은 `pConversionContext` 및 Raw 값을 활용해 정확히 온도[C]로 비선형/선형 변환하는지 확인 | **PASS** |
| `FilteringOperation` | 설정된 `lpfAlpha` (필터 계수)에 따른 디지털 1차 LPF 필터 연산 및 온도값 점진 수렴 동작 검증 | **PASS** |
| `OverTemperatureProtectionTrigger` | 연산된 실제 온도가 설정된 과온 임계값 `limitMaxTemp`를 초과할 경우 `TEMP_RESULT_OTP`로 에러 상태 변경 검증 | **PASS** |
| `UnderTemperatureProtectionTrigger` | 람다식 기반 비선형/오프셋 스케일러를 등록하고, 연산 온도가 저온 임계값 `limitMinTemp` 미만으로 내려갈 시 `TEMP_RESULT_UTP` 검출 확인 | **PASS** |
| `HardwareError` | ADC 하드웨어 읽기 오류(Mock에서 발생) 상태가 호출 레벨 및 상위 API에 정상 전파되는지 확인 | **PASS** |
| `NullPointerHandling` | API 호출 시 `NULL` 구조체 파라미터가 들어오거나 변환 함수 포인터가 세팅되지 않았을 때 `TEMP_RESULT_INVALID_PARAM` 리턴을 통한 방어 코드 검증 | **PASS** |

---

## 5. 결론 (Conclusion)
Temperature 모듈은 주입식 비선형 변환 설계 요구사항과 TDD 검증 시나리오를 100% 만족하였습니다. 복잡한 NTC 서미스터 센서 등의 비선형 변환 처리를 유연하고 안전하게 지원할 수 있는 구조적 완결성을 확보했으며, 예외 상황에 대한 방어 로직과 노이즈 감소 필터(LPF) 역시 신뢰성 있게 기능함을 유닛 테스트를 통해 입증했습니다.
