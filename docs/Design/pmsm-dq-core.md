# PMSM dq Dynamics Core Design

## 1. 개요 (Overview)
`plant/pmsm_dq.{hpp,cpp}`(namespace plant, double)의 dq 전류 적분 + 토크 API를 명세한다. 좌표 타입은 `plant_transform`의 `Dq`를 재사용, 파라미터는 `imotorplant`의 `MotorParams`를 재사용한다.

## 2. 데이터 구조 (Data Structures)
```cpp
namespace plant {

struct PmsmDqState {
    double idAmp = 0.0;   // d축 전류 [A]
    double iqAmp = 0.0;   // q축 전류 [A]
};

struct PmsmDqInput {
    PmsmDqState prevState;                // 이전 i_d, i_q [A]
    Dq          voltageDqVolt;            // 인가 v_d(=d), v_q(=q) [V] (park 출력)
    double      omegaElecRadSec = 0.0;    // 전기 각속도 ω_e [rad/s]
    double      dtSec           = 0.0;    // 적분 스텝 [s]
};

struct PmsmDqStepResult {
    PmsmDqState state;            // 적분 후 i_d, i_q [A]
    double      torqueNm = 0.0;  // 전자기 토크 [N·m]
};

}
```

## 3. API (plant/pmsm_dq.hpp)
```cpp
namespace plant {
// dq 전류 한 스텝 적분(Forward Euler) + 적분 후 전류로 토크 계산.
//   Ld<=0 / Lq<=0 / dtSec<=0 이면 적분 없이 prevState + 그 전류의 토크를 반환(방어).
PmsmDqStepResult pmsmDqStep(const PmsmDqInput& input, const MotorParams& params);

// dq 전류 → 전자기 토크 T=(3/2)P[λm·i_q+(Ld-Lq)·i_d·i_q].
double pmsmTorqueNm(const PmsmDqState& currentState, const MotorParams& params);
}
```

## 4. 수식 (motor convention, λm은 d축)
```
di_d/dt = (v_d - R·i_d + ω_e·Lq·i_q) / Ld
di_q/dt = (v_q - R·i_q - ω_e·Ld·i_d - ω_e·λm) / Lq
i_d' = i_d + dt·di_d/dt
i_q' = i_q + dt·di_q/dt
T    = 1.5·P·(λm·i_q' + (Ld - Lq)·i_d'·i_q')
```
매핑: R=resistanceOhm, Ld=inductanceDhenry, Lq=inductanceQhenry, λm=fluxWb, P=polePairs.

## 5. 위치 (plant 데이터 흐름)
```
상전압 Uvw →(clarke→park, feat-plant-transform)→ v_dq
   → [pmsmDqStep: i_dq 적분 + 토크]   ← 본 모듈(M2)
   → i_dq →(invPark→invClarke)→ 상전류 Uvw (출력)
   토크 T → 기계 동역학(J·dω/dt, feat-mechanical-dynamics, M3) → ω_m → θ_m
```

## 6. 빌드 구조 (CMake)
- `pmsm_dq_test`: `Tests/test_pmsm_dq.cpp + plant/pmsm_dq.cpp + plant/plant_transform.cpp`, 링크 `motor_plant gtest_main`, include `plant/`.
  (plant_transform.cpp는 `Dq` 사용 외 직접 의존은 없으나, 향후 변환 연계 테스트 대비 동일 타깃 구성. 최소로는 pmsm_dq.cpp만으로 충분.)

## 7. 단위 테스트 설계 (Test Strategy) — `Tests/test_pmsm_dq.cpp`
* **SingleStepFromZeroMatchesAnalytic**: 0 상태에서 한 스텝 → i_d=dt·v_d/Ld, i_q=dt·(v_q-ω_e·λm)/Lq (back-EMF λm·ω_e + 스케일 검증).
* **SpeedCouplingCrossTermSigns**: 비-0 prev(i_d=a,i_q=b), v=0, ω_e=w 한 스텝 → di_d=(-R·a+w·Lq·b)/Ld, di_q=(-R·b-w·Ld·a-w·λm)/Lq (R강하 + speed coupling 부호 검증).
* **FirstOrderResponseRotorClamped**: ω_e=0, step v_d, 다스텝 → 정상상태 i_d≈v_d/R, t=τ=Ld/R 시점 i_d≈0.632·v_d/R (전기 시정수).
* **TorqueEquationSalientAndNonSalient**: SPMSM(Ld=Lq) → T=1.5P·λm·i_q; salient(Ld≠Lq) → 릴럭턴스 항 포함 일치.
* **InvalidParamsReturnsPrevUnchanged**: Ld<=0 / Lq<=0 / dt<=0 → 적분 없이 prevState 반환(방어).
