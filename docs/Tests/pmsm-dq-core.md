# Unit Test Report (PMSM dq Dynamics Core)

## 1. 개요 (Overview)
ROS2 시뮬 트랙 Phase 2(M2)의 PMSM 전기 동역학 코어(`pmsmDqStep`/`pmsmTorqueNm`, double)에 대한 TDD 단위 테스트 결과. dq 전류 적분(Forward Euler), back-EMF·speed coupling 부호, 회전자 클램프 1차 응답, 토크식(돌극/비돌극), 방어 코드를 검증한다.

---

## 2. 테스트 환경 (Test Environment)
- **프레임워크**: Google Test (gtest)
- **빌드 시스템**: CMake / CTest (타깃 `pmsm_dq_test`)
- **테스트 대상**: `plant/pmsm_dq.cpp`
- **링크**: `motor_plant`(헤더) + `gtest_main` (plant_transform.cpp 동반 컴파일 — Dq 타입)

---

## 3. 단위 테스트 결과 요약 (Test Summary)
- **Total Tests**: 5
- **Passed**: 5 (100%)
- **Failed**: 0

TDD RED→GREEN: 스텁(0 반환) 5건 실패(RED) → 실제 구현 후 5건 통과(GREEN). 전체 `ctest` 69/69 통과(64→69, 회귀 0).

---

## 4. 상세 테스트 항목 (Test Cases Details)

| 테스트 케이스 명 | 검증 목적 | 결과 |
| :--- | :--- | :--- |
| `SingleStepFromZeroMatchesAnalytic` | 0 상태 한 스텝 → i_d=dt·v_d/Ld, i_q=dt·(v_q-ω_e·λm)/Lq (back-EMF λm·ω_e + Ld/Lq 스케일) | **PASS** |
| `SpeedCouplingCrossTermSigns` | 비-0 prev·v=0·ω_e=w 한 스텝 → R강하 + speed coupling(±ω_e·L·i) 부호 정확성 | **PASS** |
| `FirstOrderResponseRotorClamped` | ω_e=0 step v_d → t=τ=Ld/R 에서 i_d≈0.632·(v_d/R), 정상상태 v_d/R (전기 시정수 1차 응답) | **PASS** |
| `TorqueEquationSalientAndNonSalient` | SPMSM(Ld=Lq)=1.5P·λm·iq ; 돌극(Ld≠Lq) 릴럭턴스 항 (Ld-Lq)id·iq 포함 일치 | **PASS** |
| `InvalidParamsReturnsPrevUnchanged` | Ld<=0 / Lq<=0 / dt<=0 → 적분 없이 prevState 반환(0 나눗셈 방어) | **PASS** |

---

## 5. 결론 (Conclusion)
PMSM 전기 동역학 코어가 dq 전압 방정식·Forward Euler 적분·토크식을 해석해(单스텝 해석값 + 1차 응답 시정수)와 정확히 일치함을 입증했다. speed coupling 부호 버그(토크 스케일 오류의 흔한 원인)를 전용 테스트로 고정했다. 본 코어는 `feat-mechanical-dynamics`(토크→ω 적분)와 `feat-spmsm-model`(IMotorPlant 결선)에서 좌표변환·기계동역학과 결합된다.
