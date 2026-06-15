/**
 * @file    plant_transform.cpp
 * @author  sinyeop-go (tigergo98@gmail.com)
 * @brief   plant 내부 UVW↔dq 좌표변환 구현 (C++ double, amplitude-invariant)
 * @version 0.1
 * @date    2026-06-15
 * @copyright Copyright (c) 2026
 *
 * 드라이브 코어 Control/foc(float)와 동일한 amplitude-invariant 컨벤션.
 */
#include "plant_transform.hpp"

#include <cmath>

namespace plant {

/*------------------------------------------------------------------------------
------    Defines and Types
------------------------------------------------------------------------------*/
namespace {
constexpr double SQRT3_INV = 0.5773502691896258;  // 1/√3
constexpr double SQRT3_HALF = 0.8660254037844386;  // √3/2
constexpr double TWO_THIRDS = 0.6666666666666666;  // 2/3
}  // namespace

/*------------------------------------------------------------------------------
------    Global Functions
------------------------------------------------------------------------------*/
AlphaBeta clarke(const Uvw& uvw) {
    // amplitude-invariant, 3입력: 균형 가정 없이 UVW 전부 사용
    AlphaBeta ab;
    ab.alpha = TWO_THIRDS * (uvw.u - 0.5 * uvw.v - 0.5 * uvw.w);
    ab.beta  = (uvw.v - uvw.w) * SQRT3_INV;
    return ab;
}

Dq park(const AlphaBeta& ab, double thetaElecRad) {
    const double cosTh = std::cos(thetaElecRad);
    const double sinTh = std::sin(thetaElecRad);

    Dq dq;
    dq.d = ab.alpha * cosTh + ab.beta * sinTh;
    dq.q = -ab.alpha * sinTh + ab.beta * cosTh;
    return dq;
}

AlphaBeta invPark(const Dq& dq, double thetaElecRad) {
    const double cosTh = std::cos(thetaElecRad);
    const double sinTh = std::sin(thetaElecRad);

    AlphaBeta ab;
    ab.alpha = dq.d * cosTh - dq.q * sinTh;
    ab.beta  = dq.d * sinTh + dq.q * cosTh;
    return ab;
}

Uvw invClarke(const AlphaBeta& ab) {
    // amplitude-invariant 역변환 (균형 3상 출력, u+v+w=0)
    Uvw uvw;
    uvw.u = ab.alpha;
    uvw.v = -0.5 * ab.alpha + SQRT3_HALF * ab.beta;
    uvw.w = -0.5 * ab.alpha - SQRT3_HALF * ab.beta;
    return uvw;
}

}  // namespace plant
