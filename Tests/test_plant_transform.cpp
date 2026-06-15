#include <gtest/gtest.h>

#include <cmath>

#include "plant_transform.hpp"

// 컨벤션 일치 비교용: 드라이브 코어(float) FOC_* 변환
extern "C" {
#include "Control/foc/foc.h"
}

namespace {

constexpr double kPi = 3.14159265358979323846;

// 전기각 θ에서 균형 3상 정현파(피크 amp) 생성: u=amp·cosθ, v=amp·cos(θ-120°), w=amp·cos(θ+120°)
plant::Uvw balancedSinusoid(double amp, double thetaRad) {
    plant::Uvw x;
    x.u = amp * std::cos(thetaRad);
    x.v = amp * std::cos(thetaRad - 2.0 * kPi / 3.0);
    x.w = amp * std::cos(thetaRad + 2.0 * kPi / 3.0);
    return x;
}

}  // namespace

// 1. clarke → invClarke 왕복 (균형 3상 복원)
TEST(PlantTransformTest, ClarkeInvClarkeRoundTrip) {
    const plant::Uvw in = balancedSinusoid(10.0, 0.7);
    const plant::Uvw out = plant::invClarke(plant::clarke(in));
    EXPECT_NEAR(out.u, in.u, 1e-9);
    EXPECT_NEAR(out.v, in.v, 1e-9);
    EXPECT_NEAR(out.w, in.w, 1e-9);
}

// 2. park → invPark 왕복 (여러 θ)
TEST(PlantTransformTest, ParkInvParkRoundTrip) {
    const plant::AlphaBeta ab{3.0, -4.0};
    for (double theta = -kPi; theta <= kPi; theta += kPi / 5.0) {
        const plant::AlphaBeta out = plant::invPark(plant::park(ab, theta), theta);
        EXPECT_NEAR(out.alpha, ab.alpha, 1e-9) << "theta=" << theta;
        EXPECT_NEAR(out.beta, ab.beta, 1e-9) << "theta=" << theta;
    }
}

// 3. 전체 왕복: clarke→park(θ)→invPark(θ)→invClarke
TEST(PlantTransformTest, FullRoundTrip) {
    const double theta = 1.3;
    const plant::Uvw in = balancedSinusoid(7.5, 0.2);
    const plant::Uvw out =
        plant::invClarke(plant::invPark(plant::park(plant::clarke(in), theta), theta));
    EXPECT_NEAR(out.u, in.u, 1e-9);
    EXPECT_NEAR(out.v, in.v, 1e-9);
    EXPECT_NEAR(out.w, in.w, 1e-9);
}

// 4. 균형 3상 정현파를 전기각 θ로 변환 → dq 상수(DC): d≈amp, q≈0 (회전 무관)
TEST(PlantTransformTest, BalancedSinusoidGivesConstantDq) {
    const double amp = 5.0;
    for (double theta = -kPi; theta <= kPi; theta += kPi / 6.0) {
        const plant::Dq dq = plant::park(plant::clarke(balancedSinusoid(amp, theta)), theta);
        EXPECT_NEAR(dq.d, amp, 1e-9) << "theta=" << theta;
        EXPECT_NEAR(dq.q, 0.0, 1e-9) << "theta=" << theta;
    }
}

// 5. 컨벤션 일치: plant(double) ≈ 코어 FOC_*(float), float 허용오차 내
TEST(PlantTransformTest, ConventionMatchesDriveCore) {
    const plant::Uvw in = balancedSinusoid(12.0, 0.9);
    const double theta = 0.55;
    const float fEps = 1e-4f;

    // clarke
    const plant::AlphaBeta ab = plant::clarke(in);
    ABC_t cAbc = {static_cast<float>(in.u), static_cast<float>(in.v), static_cast<float>(in.w)};
    AlphaBeta_t cAb = FOC_Clark(cAbc);
    EXPECT_NEAR(ab.alpha, cAb.alpha, fEps);
    EXPECT_NEAR(ab.beta, cAb.beta, fEps);

    // park
    const plant::Dq dq = plant::park(ab, theta);
    DQ_t cDq = FOC_Park(cAb, static_cast<float>(theta));
    EXPECT_NEAR(dq.d, cDq.d, fEps);
    EXPECT_NEAR(dq.q, cDq.q, fEps);

    // invPark
    const plant::AlphaBeta abBack = plant::invPark(dq, theta);
    AlphaBeta_t cAbBack = FOC_InvPark(cDq, static_cast<float>(theta));
    EXPECT_NEAR(abBack.alpha, cAbBack.alpha, fEps);
    EXPECT_NEAR(abBack.beta, cAbBack.beta, fEps);

    // invClarke
    const plant::Uvw uvwBack = plant::invClarke(abBack);
    ABC_t cAbcBack = FOC_InvClark(cAbBack);
    EXPECT_NEAR(uvwBack.u, cAbcBack.a, fEps);
    EXPECT_NEAR(uvwBack.v, cAbcBack.b, fEps);
    EXPECT_NEAR(uvwBack.w, cAbcBack.c, fEps);
}
