# SPMSM Model (PMSM Plant Assembly) Design

## 1. 개요 (Overview)
`plant/pmsm_plant.{hpp,cpp}`(namespace plant, double)의 `PmsmPlant`(IMotorPlant 구현) 구조와 한 틱 배선을 명세한다. 물리 수식은 plant_transform(M1)·pmsm_dq(M2)·mechanical(M3) 재사용.

## 2. 클래스 (plant/pmsm_plant.hpp)
```cpp
namespace plant {
class PmsmPlant : public IMotorPlant {
public:
    void        reset(const MotorParams& params) override;
    PlantOutput step(const PlantInput& input, double dtSec) override;
    void        setLoadTorque(double loadTorqueNm) override;
private:
    MotorParams     params_{};
    PmsmDqState     currentDq_{};      // i_d, i_q [A]
    MechanicalState mech_{};           // θ_m, ω_m
    double          loadTorqueNm_ = 0.0;
};
}
```

## 3. step() 한 틱 시퀀스
```mermaid
sequenceDiagram
    participant D as 드라이브(상전압)
    participant P as PmsmPlant.step
    participant T as transform(M1)
    participant E as pmsm_dq(M2)
    participant M as mechanical(M3)

    D->>P: PlantInput(v_uvw, Vdc), dt
    P->>P: θ_e=electricalAngleRad(θ_m,P); ω_e=P·ω_m
    P->>T: clarke(v_uvw) → park(θ_e) ⇒ v_dq
    P->>E: pmsmDqStep(v_dq, i_dq_prev, ω_e, dt)
    E-->>P: i_dq_new, T
    P->>M: mechanicalStep(T, τ_load, dt)
    M-->>P: ω_m_new, θ_m_new
    P->>T: invPark(i_dq_new, θ_e) → invClarke ⇒ i_uvw
    P-->>D: PlantOutput(θ_m_new, ω_m_new, i_uvw, T)
```
- park·invPark 모두 **시작 시점 θ_e** 사용(단일 각 컨벤션). 전기→기계 순서(전기 토크로 기계 적분).

## 4. 빌드 구조 (CMake)
- `pmsm_plant_test`: `Tests/test_pmsm_plant.cpp + plant/pmsm_plant.cpp + plant/pmsm_dq.cpp + plant/mechanical.cpp + plant/plant_transform.cpp`, 링크 `motor_plant gtest_main`, include `plant/`.

## 5. 단위 테스트 설계 (Test Strategy) — `Tests/test_pmsm_plant.cpp`
* **ResetThenZeroInputStaysAtRest**: reset 후 0 전압 다스텝 → θ_m≈0, ω_m≈0, 상전류≈0.
* **UsableThroughIMotorPlantInterface**: `IMotorPlant&`로 reset/step/setLoadTorque 호출(다형 계약).
* **QAxisVoltageSpinsRotorUp**: 회전자각 피드백 기반 field-aligned v_q>0 구동 → ω_m가 0에서 상승해 양의 정상상태로 정착, 토크>0.
* **ReverseQAxisVoltageReversesDirection**: v_q<0 → ω_m<0 (부호 sanity).
* **HigherLoadGivesLowerSteadySpeed**: 동일 구동에 부하 토크↑ → 정상상태 ω_m↓.
* **SpmsmNoReluctanceTorque**: Ld=Lq에서 i_d≠0 상태라도 토크는 1.5P·λm·i_q (릴럭턴스 항 0) — PlantOutput.torqueNm로 확인.

> field-aligned 구동: 매 틱 직전 출력 θ_m로 θ_e 계산 → invPark(Dq{0,v_q},θ_e)→invClarke → 상전압. (테스트 전용 voltage-mode 구동; 정식 FOC 결합은 Phase 5.)
