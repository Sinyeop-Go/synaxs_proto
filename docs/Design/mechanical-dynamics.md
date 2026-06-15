# Mechanical Dynamics Design

## 1. 개요 (Overview)
`plant/mechanical.{hpp,cpp}`(namespace plant, double)의 회전 운동 적분 + 전기각 커플링 API를 명세한다. 파라미터는 `imotorplant`의 `MotorParams` 재사용.

## 2. 데이터 구조 (Data Structures)
```cpp
namespace plant {

struct MechanicalState {
    double mechAngleRad       = 0.0;  // θ_m [rad]
    double mechVelocityRadSec = 0.0;  // ω_m [rad/s]
};

struct MechanicalInput {
    MechanicalState prevState;            // 이전 θ_m, ω_m
    double          torqueNm     = 0.0;   // 전자기 토크 T [N·m]
    double          loadTorqueNm = 0.0;   // 부하 토크 τ_load [N·m]
    double          dtSec        = 0.0;   // 적분 스텝 [s]
};

}
```

## 3. API (plant/mechanical.hpp)
```cpp
namespace plant {
// J·dω/dt = T - B·ω - τ_load, dθ/dt = ω  (semi-implicit Euler)
//   J<=0 / dtSec<=0 이면 적분 없이 prevState 반환(방어).
MechanicalState mechanicalStep(const MechanicalInput& input, const MotorParams& params);

// 전기각 θ_e = P·θ_m 를 [0, 2π) 로 래핑.
double electricalAngleRad(double mechAngleRad, unsigned polePairs);
}
```

## 4. 수식
```
ω_m' = ω_m + dt·(T - B·ω_m - τ_load) / J       // J=inertiaKgM2, B=frictionNms
θ_m' = θ_m + dt·ω_m'                            // semi-implicit (새 ω 사용)
θ_e  = fmod(P·θ_m, 2π) ∈ [0, 2π)
```
정상상태(dω/dt=0): ω_ss = (T - τ_load) / B, 기계 시정수 τ_mech = J/B.

## 5. 위치 (plant 데이터 흐름 — 루프 폐쇄)
```
v_dq →[pmsmDqStep]→ i_dq, T(M2)
                     T →[mechanicalStep]→ ω_m, θ_m (M3)
                                          θ_e = electricalAngleRad(θ_m, P)
                                          → 다음 틱 park/invPark 에 피드백 (전기-기계 커플링)
```

## 6. 빌드 구조 (CMake)
- `mechanical_test`: `Tests/test_mechanical.cpp + plant/mechanical.cpp`, 링크 `motor_plant gtest_main`, include `plant/`.

## 7. 단위 테스트 설계 (Test Strategy) — `Tests/test_mechanical.cpp`
* **SingleStepMatchesAnalytic**: 한 스텝 → ω'=ω+dt(T-Bω-τ)/J, θ'=θ+dt·ω' 정확 일치(semi-implicit).
* **SteadyStateSpeedFromConstantTorque**: 일정 T, τ_load=0 → 정상상태 ω≈T/B, t=τ=J/B 에서 ω≈0.632·T/B (기계 1차 응답).
* **LoadTorqueReducesSteadySpeed**: τ_load>0 → 정상상태 ω≈(T-τ_load)/B.
* **AngleIntegratesVelocity**: B=0·T=0·초기 ω≠0 → θ가 ω·t로 선형 증가.
* **ElectricalAngleWrap**: θ_e=P·θ_m, [0,2π) 래핑 확인(예: P=4,θ_m=2 → 8-2π).
* **InvalidParamsReturnsPrevUnchanged**: J<=0 / dt<=0 → prevState 반환(방어).
