/**
 * @file    plant_transform.hpp
 * @author  sinyeop-go (tigergo98@gmail.com)
 * @brief   plant 내부 UVW↔dq 좌표변환 (C++ double, 시뮬 전용)
 * @version 0.1
 * @date    2026-06-15
 * @copyright Copyright (c) 2026
 *
 * 드라이브 코어(Control/foc, float)와 동일한 amplitude-invariant 컨벤션을 double로
 * 재구현한다(컨벤션 통일 — 토크/전류 스케일 일치). plant는 드라이브의 거울상이라
 * 입력 상전압을 dq로 풀고(clarke→park) dq 전류를 상전류로 되돌린다(invPark→invClarke).
 * 단위/정밀도 정책: docs/Design/units.md.
 */
#ifndef SINAXIS_PLANT_PLANT_TRANSFORM_HPP
#define SINAXIS_PLANT_PLANT_TRANSFORM_HPP

namespace plant {

/*------------------------------------------------------------------------------
------    Defines and Types
------------------------------------------------------------------------------*/
struct Uvw       { double u = 0.0; double v = 0.0; double w = 0.0; };  ///< 3상 (U,V,W)
struct AlphaBeta { double alpha = 0.0; double beta = 0.0; };           ///< 정지좌표 αβ
struct Dq        { double d = 0.0; double q = 0.0; };                  ///< 회전좌표 dq

/*------------------------------------------------------------------------------
------    Global Functions
------------------------------------------------------------------------------*/
/** @brief abc→αβ (amplitude-invariant, 3입력). */
AlphaBeta clarke(const Uvw& uvw);

/** @brief αβ→dq 회전 (전기각 thetaElecRad [rad]). */
Dq park(const AlphaBeta& ab, double thetaElecRad);

/** @brief dq→αβ 역회전 (전기각 thetaElecRad [rad]). */
AlphaBeta invPark(const Dq& dq, double thetaElecRad);

/** @brief αβ→abc (amplitude-invariant, 균형 3상 출력). */
Uvw invClarke(const AlphaBeta& ab);

}  // namespace plant

#endif  // SINAXIS_PLANT_PLANT_TRANSFORM_HPP
/**< end of file */
