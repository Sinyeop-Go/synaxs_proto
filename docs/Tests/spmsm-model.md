# Unit Test Report (SPMSM Model — PMSM Plant Assembly)

## 1. 개요 (Overview)
ROS2 시뮬 트랙 Phase 4의 `PmsmPlant`(IMotorPlant 구현, 변환+전기+기계 조립)에 대한 TDD 통합 단위 테스트 결과. 한 틱 배선의 정합성, 다형 계약, field-aligned 구동 시 회전자 가속·정상상태·부호·부하 영향을 검증한다. 부품별 정밀도는 M1~M3 단위 테스트가 이미 보장.

---

## 2. 테스트 환경 (Test Environment)
- **프레임워크**: Google Test (gtest)
- **빌드 시스템**: CMake / CTest (타깃 `pmsm_plant_test`)
- **테스트 대상**: `plant/pmsm_plant.cpp` (+ pmsm_dq/mechanical/plant_transform 동반 컴파일)
- **링크**: `motor_plant`(헤더) + `gtest_main`

---

## 3. 단위 테스트 결과 요약 (Test Summary)
- **Total Tests**: 6
- **Passed**: 6 (100%)
- **Failed**: 0

TDD RED→GREEN: 스텁 단계 핵심 4건 실패(RED; reset/interface 2건은 스텁 0이 "정지"와 우연 일치) → 조립 구현 후 6건 통과(GREEN). 전체 `ctest` 81/81 통과(75→81, 회귀 0).

---

## 4. 상세 테스트 항목 (Test Cases Details)

| 테스트 케이스 명 | 검증 목적 | 결과 |
| :--- | :--- | :--- |
| `ResetThenZeroInputStaysAtRest` | reset 후 0 전압 다스텝 → θ_m·ω_m·상전류·토크 ≈ 0 (정지 유지) | **PASS** |
| `UsableThroughIMotorPlantInterface` | `IMotorPlant&` 다형 호출(reset/step/setLoadTorque), 유한 출력 | **PASS** |
| `QAxisVoltageSpinsRotorUp` | field-aligned v_q>0 → ω_m 0에서 상승해 양의 정상상태(0.4s↔0.5s 정착), 토크>0 | **PASS** |
| `ReverseQAxisVoltageReversesDirection` | v_q<0 → ω_m<0 (부호 sanity) | **PASS** |
| `HigherLoadGivesLowerSteadySpeed` | 동일 구동에 부하 토크↑ → 정상상태 ω_m↓ | **PASS** |
| `SpmsmProducesPositiveTorqueUnderQAxisDrive` | SPMSM(Ld=Lq) q축 구동 → 양의 토크(λm·i_q 지배) | **PASS** |

> field-aligned 구동: 매 틱 직전 출력 θ_m로 θ_e 계산 → invPark(Dq{0,v_q},θ_e)→invClarke → 상전압. 테스트 전용 voltage-mode; 정식 FOC 결합은 Phase 5.

---

## 5. 결론 (Conclusion)
변환(M1)·전기(M2)·기계(M3)를 한 틱으로 조립한 `PmsmPlant`가 IMotorPlant 계약을 만족하고, field-aligned 전압 구동에서 회전자가 물리적으로 타당하게(가속→정착, 부호, 부하 의존) 거동함을 입증했다. 이로써 전기↔기계 폐루프 배선이 검증되었다. IPMSM/AFPM은 본 코드 그대로 `MotorParams`만 바꿔 동작(다형성 = 파라미터). `sim_runner`의 DummyPlant 교체는 회전자각 피드백 구동(FOC)이 필요하므로 Phase 5(`feat-drive-core-c`)로 연기.
