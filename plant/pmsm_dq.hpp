/**
 * @file    pmsm_dq.hpp
 * @author  sinyeop-go (tigergo98@gmail.com)
 * @brief   PMSM 전기 동역학 코어 — dq 전류 적분 + 전자기 토크 (C++ double, 시뮬 전용)
 * @version 0.1
 * @date    2026-06-15
 * @copyright Copyright (c) 2026
 *
 * dq 좌표 전압 방정식을 Forward Euler로 한 스텝 적분하고 토크를 계산하는 순수 함수.
 * SPMSM/IPMSM 공통(파라미터 Ld,Lq 차이로 구분). 좌표 타입은 plant_transform의 Dq,
 * 파라미터는 imotorplant의 MotorParams 재사용. amplitude-invariant 컨벤션.
 * 단위/정밀도 정책: docs/Design/units.md.
 */
#ifndef SINAXIS_PLANT_PMSM_DQ_HPP
#define SINAXIS_PLANT_PMSM_DQ_HPP

/*------------------------------------------------------------------------------
------    Includes
------------------------------------------------------------------------------*/
#include "imotorplant.hpp"     // plant::MotorParams
#include "plant_transform.hpp" // plant::Dq

namespace plant {

/*------------------------------------------------------------------------------
------    Defines and Types
------------------------------------------------------------------------------*/
/** @brief dq 전류 상태. */
struct PmsmDqState {
    double idAmp = 0.0;   ///< d축 전류 [A]
    double iqAmp = 0.0;   ///< q축 전류 [A]
};

/** @brief pmsmDqStep 입력 (인자 4개 초과 → 구조체로 묶음). */
struct PmsmDqInput {
    PmsmDqState prevState;                ///< 이전 i_d, i_q [A]
    Dq          voltageDqVolt;            ///< 인가 v_d(=d), v_q(=q) [V]
    double      omegaElecRadSec = 0.0;    ///< 전기 각속도 ω_e [rad/s]
    double      dtSec           = 0.0;    ///< 적분 스텝 [s]
};

/** @brief pmsmDqStep 결과. */
struct PmsmDqStepResult {
    PmsmDqState state;            ///< 적분 후 i_d, i_q [A]
    double      torqueNm = 0.0;  ///< 전자기 토크 [N·m]
};

/*------------------------------------------------------------------------------
------    Global Functions
------------------------------------------------------------------------------*/
/**
 * @brief dq 전류 한 스텝 적분(Forward Euler) + 적분 후 전류로 토크 계산.
 * @note  Ld<=0 / Lq<=0 / dtSec<=0 이면 적분 없이 prevState + 그 전류의 토크 반환(방어).
 *
 * @param input  이전 상태 + 인가 v_dq + ω_e + dt
 * @param params 모터 전기 파라미터(R/Ld/Lq/λm/P 사용)
 * @return PmsmDqStepResult 적분 후 전류 + 토크
 */
PmsmDqStepResult pmsmDqStep(const PmsmDqInput& input, const MotorParams& params);

/**
 * @brief dq 전류 → 전자기 토크 T=(3/2)P[λm·i_q+(Ld-Lq)·i_d·i_q].
 *
 * @param currentState dq 전류 [A]
 * @param params       모터 전기 파라미터
 * @return double 토크 [N·m]
 */
double pmsmTorqueNm(const PmsmDqState& currentState, const MotorParams& params);

}  // namespace plant

#endif  // SINAXIS_PLANT_PMSM_DQ_HPP
/**< end of file */
