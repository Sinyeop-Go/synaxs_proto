/**
 * @file    pmsm_plant.cpp
 * @author  sinyeop-go (tigergo98@gmail.com)
 * @brief   PMSM plant 조립 구현 (C++ double) — 변환·전기·기계 배선
 * @version 0.1
 * @date    2026-06-15
 * @copyright Copyright (c) 2026
 */
#include "pmsm_plant.hpp"

#include "plant_transform.hpp"

namespace plant {

void PmsmPlant::reset(const MotorParams& params) {
    params_       = params;
    currentDq_    = PmsmDqState{};
    mech_         = MechanicalState{};
    loadTorqueNm_ = 0.0;
}

void PmsmPlant::setLoadTorque(double loadTorqueNm) {
    loadTorqueNm_ = loadTorqueNm;
}

PlantOutput PmsmPlant::step(const PlantInput& input, double dtSec) {
    // 1. 시작 시점 전기각 / 전기 각속도 (회전자 = θ_m_prev)
    const double thetaElec = electricalAngleRad(mech_.mechAngleRad, params_.polePairs);
    const double omegaElec = static_cast<double>(params_.polePairs) * mech_.mechVelocityRadSec;

    // 2. 상전압 → dq (clarke → park)
    const Uvw vUvw{input.phaseVoltageUvolt, input.phaseVoltageVvolt, input.phaseVoltageWvolt};
    const Dq  vDq = park(clarke(vUvw), thetaElec);

    // 3. 전기 동역학: 전류 적분 + 토크
    PmsmDqInput dqIn;
    dqIn.prevState       = currentDq_;
    dqIn.voltageDqVolt   = vDq;
    dqIn.omegaElecRadSec = omegaElec;
    dqIn.dtSec           = dtSec;
    const PmsmDqStepResult dqResult = pmsmDqStep(dqIn, params_);
    currentDq_ = dqResult.state;

    // 4. 기계 동역학: 토크 → ω, θ
    MechanicalInput mechIn;
    mechIn.prevState    = mech_;
    mechIn.torqueNm     = dqResult.torqueNm;
    mechIn.loadTorqueNm = loadTorqueNm_;
    mechIn.dtSec        = dtSec;
    mech_ = mechanicalStep(mechIn, params_);

    // 5. dq 전류 → 상전류 (시작 시점 θ_e 로 일관: invPark → invClarke)
    const Uvw iUvw = invClarke(invPark(Dq{currentDq_.idAmp, currentDq_.iqAmp}, thetaElec));

    // 6. 피드백 출력
    PlantOutput out;
    out.mechAngleRad       = mech_.mechAngleRad;
    out.mechVelocityRadSec = mech_.mechVelocityRadSec;
    out.phaseCurrentUamp   = iUvw.u;
    out.phaseCurrentVamp   = iUvw.v;
    out.phaseCurrentWamp   = iUvw.w;
    out.torqueNm           = dqResult.torqueNm;
    return out;
}

}  // namespace plant
