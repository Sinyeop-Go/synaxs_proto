# Unit Test Report (IPMSM Model — Saliency via Parameters)

## 1. 개요 (Overview)
ROS2 시뮬 트랙 Phase 4의 IPMSM 추가에 대한 TDD 단위 테스트 결과. **새 물리 코드 없이** `MotorParams` 프리셋(Ld≠Lq)만으로 같은 `PmsmPlant`가 릴럭턴스 토크를 내고 정상 거동하는지(다형성=파라미터) 검증한다.

---

## 2. 테스트 환경 (Test Environment)
- **프레임워크**: Google Test (gtest)
- **빌드 시스템**: CMake / CTest (타깃 `ipmsm_model_test`)
- **테스트 대상**: `plant/motor_presets.hpp`(프리셋) + `plant/pmsm_plant.cpp`·`pmsm_dq.cpp`(불변, 파라미터로 구동)
- **링크**: `motor_plant`(헤더) + `gtest_main`

---

## 3. 단위 테스트 결과 요약 (Test Summary)
- **Total Tests**: 3
- **Passed**: 3 (100%)
- **Failed**: 0

TDD RED→GREEN: `motor_presets.hpp` 부재 컴파일 실패(RED) → 프리셋 추가 후 3건 통과(GREEN). 전체 `ctest` 84/84 통과(81→84, 회귀 0).

---

## 4. 상세 테스트 항목 (Test Cases Details)

| 테스트 케이스 명 | 검증 목적 | 결과 |
| :--- | :--- | :--- |
| `PresetsSanity` | spmsmPreset Ld==Lq; ipmsmPreset Ld≠Lq, 모든 값 양수 | **PASS** |
| `SamePlantCodeRunsIpmsm` | 같은 `PmsmPlant`를 `ipmsmPreset()`로 field-aligned 구동 → 가속(ω_m>0). 코드 변경 없이 동작(다형 계약) | **PASS** |
| `ReluctanceTorqueActiveForIpmsm` | i_d≠0·i_q≠0 에서 토크 = 1.5P[λm·iq+(Ld-Lq)id·iq], 릴럭턴스 항 ≠ 0, 무돌극 값과 다름 | **PASS** |

---

## 5. 결론 (Conclusion)
IPMSM이 `PmsmPlant` 코드 변경 없이 `MotorParams`(Ld≠Lq) 교체만으로 동작하고, SPMSM에서 0이던 릴럭턴스 토크가 활성화됨을 입증했다. "다형성 = 파라미터" 설계가 검증되었다. AFPM(`feat-afpm-model`)도 동일하게 프리셋 추가로 처리되며, BLDC(옵션)만 사다리꼴 역기전력 등 별도 물리가 필요하다.
