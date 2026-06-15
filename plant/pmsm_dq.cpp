/**
 * @file    pmsm_dq.cpp
 * @author  sinyeop-go (tigergo98@gmail.com)
 * @brief   PMSM 전기 동역학 코어 구현 (C++ double, Forward Euler)
 * @version 0.1
 * @date    2026-06-15
 * @copyright Copyright (c) 2026
 *
 * motor convention(λm은 d축), amplitude-invariant dq.
 *   di_d/dt = (v_d - R·i_d + ω_e·Lq·i_q) / Ld
 *   di_q/dt = (v_q - R·i_q - ω_e·Ld·i_d - ω_e·λm) / Lq
 *   T = (3/2)·P·(λm·i_q + (Ld-Lq)·i_d·i_q)
 */
#include "pmsm_dq.hpp"

namespace plant {

double pmsmTorqueNm(const PmsmDqState& currentState, const MotorParams& params) {
    const double polePairs = static_cast<double>(params.polePairs);
    const double saliencyTorque =
        (params.inductanceDhenry - params.inductanceQhenry) * currentState.idAmp * currentState.iqAmp;
    return 1.5 * polePairs *
           (params.fluxWb * currentState.iqAmp + saliencyTorque);
}

PmsmDqStepResult pmsmDqStep(const PmsmDqInput& input, const MotorParams& params) {
    const double resistanceOhm = params.resistanceOhm;
    const double inductanceD   = params.inductanceDhenry;
    const double inductanceQ   = params.inductanceQhenry;
    const double fluxWb        = params.fluxWb;

    // 방어: 0 나눗셈/무효 스텝이면 적분하지 않고 이전 상태 반환
    if (inductanceD <= 0.0 || inductanceQ <= 0.0 || input.dtSec <= 0.0) {
        PmsmDqStepResult guarded;
        guarded.state    = input.prevState;
        guarded.torqueNm = pmsmTorqueNm(input.prevState, params);
        return guarded;
    }

    const double idAmp = input.prevState.idAmp;
    const double iqAmp = input.prevState.iqAmp;
    const double vd    = input.voltageDqVolt.d;
    const double vq    = input.voltageDqVolt.q;
    const double omegaElec = input.omegaElecRadSec;

    // dq 전압 방정식 → 전류 미분
    const double diDtAmpSec =
        (vd - resistanceOhm * idAmp + omegaElec * inductanceQ * iqAmp) / inductanceD;
    const double diQtAmpSec =
        (vq - resistanceOhm * iqAmp - omegaElec * inductanceD * idAmp - omegaElec * fluxWb) /
        inductanceQ;

    // Forward Euler 적분
    PmsmDqStepResult result;
    result.state.idAmp = idAmp + input.dtSec * diDtAmpSec;
    result.state.iqAmp = iqAmp + input.dtSec * diQtAmpSec;
    result.torqueNm    = pmsmTorqueNm(result.state, params);
    return result;
}

}  // namespace plant
