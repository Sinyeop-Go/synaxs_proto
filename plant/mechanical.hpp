/**
 * @file    mechanical.hpp
 * @author  sinyeop-go (tigergo98@gmail.com)
 * @brief   회전 기계 동역학 코어 — ω·θ 적분 + 전기각 커플링 (C++ double, 시뮬 전용)
 * @version 0.1
 * @date    2026-06-15
 * @copyright Copyright (c) 2026
 *
 * 전자기 토크를 받아 J·dω/dt = T - B·ω - τ_load, dθ/dt = ω 를 semi-implicit Euler로
 * 적분하는 순수 함수. 전기각 θ_e = P·θ_m(전기-기계 커플링)을 [0,2π)로 래핑해 제공.
 * 파라미터는 imotorplant의 MotorParams 재사용. 단위/정밀도 정책: docs/Design/units.md.
 */
#ifndef SINAXIS_PLANT_MECHANICAL_HPP
#define SINAXIS_PLANT_MECHANICAL_HPP

/*------------------------------------------------------------------------------
------    Includes
------------------------------------------------------------------------------*/
#include "imotorplant.hpp"  // plant::MotorParams

namespace plant {

/*------------------------------------------------------------------------------
------    Defines and Types
------------------------------------------------------------------------------*/
/** @brief 회전 기계 상태. */
struct MechanicalState {
    double mechAngleRad       = 0.0;  ///< 기계각 θ_m [rad]
    double mechVelocityRadSec = 0.0;  ///< 기계 각속도 ω_m [rad/s]
};

/** @brief mechanicalStep 입력 (인자 4개 초과 → 구조체로 묶음). */
struct MechanicalInput {
    MechanicalState prevState;            ///< 이전 θ_m, ω_m
    double          torqueNm     = 0.0;   ///< 전자기 토크 T [N·m]
    double          loadTorqueNm = 0.0;   ///< 부하 토크 τ_load [N·m]
    double          dtSec        = 0.0;   ///< 적분 스텝 [s]
};

/*------------------------------------------------------------------------------
------    Global Functions
------------------------------------------------------------------------------*/
/**
 * @brief 회전 운동 한 스텝 적분(semi-implicit Euler).
 * @note  J<=0 / dtSec<=0 이면 적분 없이 prevState 반환(방어).
 *
 * @param input  이전 상태 + 토크 + 부하 토크 + dt
 * @param params 모터 파라미터(J=inertiaKgM2, B=frictionNms 사용)
 * @return MechanicalState 적분 후 θ_m, ω_m
 */
MechanicalState mechanicalStep(const MechanicalInput& input, const MotorParams& params);

/**
 * @brief 전기각 θ_e = P·θ_m 를 [0, 2π) 로 래핑해 반환.
 *
 * @param mechAngleRad 기계각 θ_m [rad]
 * @param polePairs    극쌍수 P
 * @return double 전기각 θ_e [rad], [0, 2π)
 */
double electricalAngleRad(double mechAngleRad, unsigned polePairs);

}  // namespace plant

#endif  // SINAXIS_PLANT_MECHANICAL_HPP
/**< end of file */
