# Unit Test Report (Mechanical Dynamics)

## 1. 개요 (Overview)
ROS2 시뮬 트랙 Phase 3(M3)의 회전 기계 동역학 코어(`mechanicalStep`/`electricalAngleRad`, double)에 대한 TDD 단위 테스트 결과. ω·θ 적분(semi-implicit Euler), 정상상태 속도, 기계 1차 응답, 각도 적분, 전기각 래핑, 방어 코드를 검증한다.

---

## 2. 테스트 환경 (Test Environment)
- **프레임워크**: Google Test (gtest)
- **빌드 시스템**: CMake / CTest (타깃 `mechanical_test`)
- **테스트 대상**: `plant/mechanical.cpp`
- **링크**: `motor_plant`(헤더) + `gtest_main`

---

## 3. 단위 테스트 결과 요약 (Test Summary)
- **Total Tests**: 6
- **Passed**: 6 (100%)
- **Failed**: 0

TDD RED→GREEN: 스텁(0 반환) 6건 실패(RED) → 실제 구현 후 6건 통과(GREEN). 전체 `ctest` 75/75 통과(69→75, 회귀 0).

---

## 4. 상세 테스트 항목 (Test Cases Details)

| 테스트 케이스 명 | 검증 목적 | 결과 |
| :--- | :--- | :--- |
| `SingleStepMatchesAnalytic` | 한 스텝 → ω'=ω+dt(T-Bω-τ)/J, θ'=θ+dt·ω' (semi-implicit) 정확 일치 | **PASS** |
| `SteadyStateSpeedFromConstantTorque` | 일정 T → 정상상태 ω≈T/B, t=τ=J/B 에서 0.632·T/B (기계 1차 응답) | **PASS** |
| `LoadTorqueReducesSteadySpeed` | τ_load>0 → 정상상태 ω≈(T-τ_load)/B | **PASS** |
| `AngleIntegratesVelocity` | B=0·T=0·초기 ω → θ=ω·t 선형 증가, ω 불변 | **PASS** |
| `ElectricalAngleWrap` | θ_e=P·θ_m 의 [0,2π) 래핑(예: P=4,θ_m=2 → 8-2π) | **PASS** |
| `InvalidParamsReturnsPrevUnchanged` | J<=0 / dt<=0 → 적분 없이 prevState 반환(방어) | **PASS** |

---

## 5. 결론 (Conclusion)
회전 기계 동역학이 운동 방정식·semi-implicit 적분·정상상태(ω_ss=(T-τ_load)/B)·기계 시정수(τ=J/B)와 정확히 일치함을 입증했다. 전기각 커플링(θ_e=P·θ_m 래핑)으로 전기-기계 결합 준비를 완료했다. 본 코어는 `feat-spmsm-model`에서 좌표변환(M1)·전기동역학(M2)과 결합되어 `IMotorPlant` 구현체로 조립되며 DummyPlant를 대체한다.
