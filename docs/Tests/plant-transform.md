# Unit Test Report (Plant Transform UVW↔dq)

## 1. 개요 (Overview)
ROS2 시뮬 트랙 Phase 1(M1)의 plant 내부 좌표변환(`clarke`/`park`/`invPark`/`invClarke`, double)에 대한 TDD 단위 테스트 결과. 드라이브 코어(`Control/foc`, float)와 동일한 amplitude-invariant 컨벤션을 따르는지, 왕복 무결성과 균형 3상→dq 상수성을 검증한다.

---

## 2. 테스트 환경 (Test Environment)
- **프레임워크**: Google Test (gtest)
- **빌드 시스템**: CMake / CTest (타깃 `plant_transform_test`)
- **테스트 대상**: `plant/plant_transform.cpp`
- **링크**: `motor_plant`(헤더) + `drive_core`(코어 `FOC_*` 비교) + `gtest_main`

---

## 3. 단위 테스트 결과 요약 (Test Summary)
- **Total Tests**: 5
- **Passed**: 5 (100%)
- **Failed**: 0

TDD RED→GREEN: 스텁(0 반환) 단계 5건 실패(RED) → 실제 구현 후 5건 통과(GREEN). 전체 `ctest` 64/64 통과(59→64, 회귀 0).

---

## 4. 상세 테스트 항목 (Test Cases Details)

| 테스트 케이스 명 | 검증 목적 | 결과 |
| :--- | :--- | :--- |
| `ClarkeInvClarkeRoundTrip` | 균형 3상 → clarke → invClarke ≈ 원본(왕복 무결) | **PASS** |
| `ParkInvParkRoundTrip` | 여러 θ에서 αβ → park → invPark ≈ 원본 | **PASS** |
| `FullRoundTrip` | 균형 3상 → clarke→park(θ)→invPark(θ)→invClarke ≈ 원본 | **PASS** |
| `BalancedSinusoidGivesConstantDq` | 균형 3상 정현파(피크 A)를 전기각 θ로 변환 → d≈A, q≈0 (회전 무관 상수 DC, amplitude-invariant 정의) | **PASS** |
| `ConventionMatchesDriveCore` | 동일 입력에서 plant(double) ≈ 코어 `FOC_Clark/Park/InvPark/InvClark`(float), float 허용오차 내 — 컨벤션 통일 입증 | **PASS** |

---

## 5. 결론 (Conclusion)
plant 좌표변환 4종이 amplitude-invariant 컨벤션으로 드라이브 코어와 일치(ConventionMatchesDriveCore)하며, 왕복 무결성과 균형 3상→dq 상수성(피크 진폭 = d축 크기)을 100% 만족함을 정량 입증했다. 이 변환은 `feat-pmsm-dq-core`의 dq 동역학 적분 입출력 경로(상전압→dq, dq전류→상전류)에 사용된다.
