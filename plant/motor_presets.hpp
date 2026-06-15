/**
 * @file    motor_presets.hpp
 * @author  sinyeop-go (tigergo98@gmail.com)
 * @brief   모터 타입별 MotorParams 프리셋 (C++ double, 시뮬 전용, 헤더 전용)
 * @version 0.1
 * @date    2026-06-15
 * @copyright Copyright (c) 2026
 *
 * SPMSM/IPMSM/AFPM은 PmsmPlant 코드를 공유하고 파라미터만 다르다(다형성=파라미터).
 * 모터 타입별 대표 파라미터를 인자 없는 named 프리셋으로 제공한다.
 */
#ifndef SINAXIS_PLANT_MOTOR_PRESETS_HPP
#define SINAXIS_PLANT_MOTOR_PRESETS_HPP

/*------------------------------------------------------------------------------
------    Includes
------------------------------------------------------------------------------*/
#include "imotorplant.hpp"  // plant::MotorParams

namespace plant {

/*------------------------------------------------------------------------------
------    Global Functions
------------------------------------------------------------------------------*/
/** @brief SPMSM 대표 파라미터 (표면부착형, Ld=Lq → 릴럭턴스 토크 0). */
inline MotorParams spmsmPreset() {
    MotorParams p;
    p.resistanceOhm    = 1.0;     // R [Ω]
    p.inductanceDhenry = 0.01;    // Ld [H]
    p.inductanceQhenry = 0.01;    // Lq [H] (=Ld)
    p.fluxWb           = 0.1;     // λm [Wb]
    p.inertiaKgM2      = 0.001;   // J [kg·m²]
    p.frictionNms      = 0.01;    // B [N·m·s]
    p.polePairs        = 4;       // P
    return p;
}

/** @brief IPMSM 대표 파라미터 (매입형, Ld≠Lq, Lq>Ld → 릴럭턴스 토크 활성). */
inline MotorParams ipmsmPreset() {
    MotorParams p = spmsmPreset();
    p.inductanceDhenry = 0.008;   // Ld [H]
    p.inductanceQhenry = 0.012;   // Lq [H] (>Ld, 돌극)
    return p;
}

/** @brief AFPM 대표 파라미터 (축방향 자속, dq 모델 동일 — 통상 극쌍수↑, 인덕턴스↓). */
inline MotorParams afpmPreset() {
    MotorParams p;
    p.resistanceOhm    = 0.5;     // R [Ω]
    p.inductanceDhenry = 0.005;   // Ld [H]
    p.inductanceQhenry = 0.005;   // Lq [H] (=Ld)
    p.fluxWb           = 0.15;    // λm [Wb]
    p.inertiaKgM2      = 0.002;   // J [kg·m²]
    p.frictionNms      = 0.015;   // B [N·m·s]
    p.polePairs        = 8;       // P (축방향 자속 — 다극)
    return p;
}

}  // namespace plant

#endif  // SINAXIS_PLANT_MOTOR_PRESETS_HPP
/**< end of file */
