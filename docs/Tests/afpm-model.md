# Unit Test Report (AFPM Model — Axial Flux PM via Parameters)

## 1. 개요 (Overview)
ROS2 시뮬 트랙 Phase 4의 AFPM 추가에 대한 TDD 단위 테스트 결과. **새 물리 코드 없이** `afpmPreset()`(MotorParams)만으로 같은 `PmsmPlant`가 동작함(인터페이스 무변경)을 검증한다. IPMSM과 동일 패턴.

---

## 2. 테스트 환경 (Test Environment)
- **프레임워크**: Google Test (gtest)
- **빌드 시스템**: CMake / CTest (타깃 `afpm_model_test`)
- **테스트 대상**: `plant/motor_presets.hpp`(afpmPreset) + `plant/pmsm_plant.cpp`(불변, 파라미터로 구동)
- **링크**: `motor_plant`(헤더) + `gtest_main`

---

## 3. 단위 테스트 결과 요약 (Test Summary)
- **Total Tests**: 2
- **Passed**: 2 (100%)
- **Failed**: 0

TDD RED→GREEN: `afpmPreset` 미정의 컴파일 실패(RED) → 프리셋 추가 후 2건 통과(GREEN). 전체 `ctest` 86/86 통과(84→86, 회귀 0).

---

## 4. 상세 테스트 항목 (Test Cases Details)

| 테스트 케이스 명 | 검증 목적 | 결과 |
| :--- | :--- | :--- |
| `AfpmPresetSanity` | afpmPreset 값 양수, polePairs≥1, SPMSM 프리셋과 구별(다른 모터) | **PASS** |
| `SamePlantCodeRunsAfpm` | 같은 `PmsmPlant`를 `afpmPreset()`로 field-aligned 구동 → 가속(ω_m>0). 코드/인터페이스 무변경(다형 계약) | **PASS** |

---

## 5. 결론 (Conclusion)
AFPM이 `PmsmPlant`·인터페이스 변경 없이 `afpmPreset()` 추가만으로 동작함을 입증했다. SPMSM·IPMSM·AFPM 세 dq 동기기 모델이 모두 "다형성=파라미터"로 처리됨이 확정되었다. 남은 BLDC(옵션)만 사다리꼴 역기전력 등 별도 물리가 필요하다.
