/**
 * @file    mechanical.cpp
 * @author  sinyeop-go (tigergo98@gmail.com)
 * @brief   회전 기계 동역학 코어 구현 (C++ double, semi-implicit Euler)
 * @version 0.1
 * @date    2026-06-15
 * @copyright Copyright (c) 2026
 *
 *   J·dω/dt = T - B·ω - τ_load,  dθ/dt = ω
 *   θ_e = fmod(P·θ_m, 2π) ∈ [0, 2π)
 */
#include "mechanical.hpp"

#include <cmath>

namespace plant {

/*------------------------------------------------------------------------------
------    Defines and Types
------------------------------------------------------------------------------*/
namespace {
constexpr double TWO_PI = 6.283185307179586;  // 2π
}  // namespace

/*------------------------------------------------------------------------------
------    Global Functions
------------------------------------------------------------------------------*/
MechanicalState mechanicalStep(const MechanicalInput& input, const MotorParams& params) {
    const double inertiaKgM2 = params.inertiaKgM2;
    const double frictionNms = params.frictionNms;

    // 방어: 0 나눗셈/무효 스텝이면 적분하지 않고 이전 상태 반환
    if (inertiaKgM2 <= 0.0 || input.dtSec <= 0.0) {
        return input.prevState;
    }

    const double omega = input.prevState.mechVelocityRadSec;

    // J·dω/dt = T - B·ω - τ_load
    const double angularAccelRadSec2 =
        (input.torqueNm - frictionNms * omega - input.loadTorqueNm) / inertiaKgM2;

    // semi-implicit Euler: ω 먼저 갱신, θ는 새 ω 사용
    MechanicalState next;
    next.mechVelocityRadSec = omega + input.dtSec * angularAccelRadSec2;
    next.mechAngleRad       = input.prevState.mechAngleRad + input.dtSec * next.mechVelocityRadSec;
    return next;
}

double electricalAngleRad(double mechAngleRad, unsigned polePairs) {
    double thetaElec = std::fmod(static_cast<double>(polePairs) * mechAngleRad, TWO_PI);
    if (thetaElec < 0.0) {
        thetaElec += TWO_PI;  // [0, 2π) 보장
    }
    return thetaElec;
}

}  // namespace plant
