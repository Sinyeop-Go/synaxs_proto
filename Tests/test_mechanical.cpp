#include <gtest/gtest.h>

#include <cmath>

#include "mechanical.hpp"

namespace {

constexpr double kPi = 3.14159265358979323846;

plant::MotorParams makeParams() {
    plant::MotorParams p;
    p.inertiaKgM2 = 0.001;   // J
    p.frictionNms = 0.01;    // B
    p.polePairs   = 4;       // P
    return p;
}

}  // namespace

// 1. 한 스텝 해석값 일치 (semi-implicit: θ에 새 ω 사용)
TEST(MechanicalTest, SingleStepMatchesAnalytic) {
    const plant::MotorParams p = makeParams();
    plant::MechanicalInput in;
    in.prevState = {0.2, 3.0};   // θ=0.2, ω=3.0
    in.torqueNm = 0.05;
    in.loadTorqueNm = 0.01;
    in.dtSec = 1e-4;

    const plant::MechanicalState s = plant::mechanicalStep(in, p);

    const double expOmega = in.prevState.mechVelocityRadSec +
        in.dtSec * (in.torqueNm - p.frictionNms * in.prevState.mechVelocityRadSec - in.loadTorqueNm) /
        p.inertiaKgM2;
    const double expTheta = in.prevState.mechAngleRad + in.dtSec * expOmega;  // semi-implicit
    EXPECT_NEAR(s.mechVelocityRadSec, expOmega, 1e-12);
    EXPECT_NEAR(s.mechAngleRad, expTheta, 1e-12);
}

// 2. 일정 토크 → 1차 응답: 정상상태 T/B, t=τ=J/B 에서 0.632·T/B
TEST(MechanicalTest, SteadyStateSpeedFromConstantTorque) {
    const plant::MotorParams p = makeParams();
    const double torque = 0.05;
    const double dt = 1e-5;
    const double tau = p.inertiaKgM2 / p.frictionNms;     // J/B = 0.1s
    const double steady = torque / p.frictionNms;          // T/B = 5 rad/s

    plant::MechanicalState st{0.0, 0.0};
    const unsigned stepsToTau = static_cast<unsigned>(tau / dt);  // 10000

    for (unsigned i = 0; i < stepsToTau; ++i) {
        plant::MechanicalInput in;
        in.prevState = st;
        in.torqueNm = torque;
        in.dtSec = dt;
        st = plant::mechanicalStep(in, p);
    }
    EXPECT_NEAR(st.mechVelocityRadSec, 0.6321 * steady, 0.02 * steady);

    for (unsigned i = 0; i < 4 * stepsToTau; ++i) {  // 5τ 까지
        plant::MechanicalInput in;
        in.prevState = st;
        in.torqueNm = torque;
        in.dtSec = dt;
        st = plant::mechanicalStep(in, p);
    }
    EXPECT_NEAR(st.mechVelocityRadSec, steady, 0.01 * steady);
}

// 3. 부하 토크가 정상상태 속도를 낮춤: ω_ss=(T-τ_load)/B
TEST(MechanicalTest, LoadTorqueReducesSteadySpeed) {
    const plant::MotorParams p = makeParams();
    const double torque = 0.05;
    const double load = 0.02;
    const double dt = 1e-5;
    const double steady = (torque - load) / p.frictionNms;  // 3 rad/s

    plant::MechanicalState st{0.0, 0.0};
    for (unsigned i = 0; i < 100000; ++i) {  // 충분히 적분(>>5τ)
        plant::MechanicalInput in;
        in.prevState = st;
        in.torqueNm = torque;
        in.loadTorqueNm = load;
        in.dtSec = dt;
        st = plant::mechanicalStep(in, p);
    }
    EXPECT_NEAR(st.mechVelocityRadSec, steady, 0.01 * steady);
}

// 4. 각도가 속도를 적분: B=0, T=0, 초기 ω 일정 → θ = ω·t 선형
TEST(MechanicalTest, AngleIntegratesVelocity) {
    plant::MotorParams p = makeParams();
    p.frictionNms = 0.0;  // 마찰 0 → ω 유지
    const double omega0 = 2.5;
    const double dt = 1e-4;
    const unsigned steps = 1000;

    plant::MechanicalState st{0.0, omega0};
    for (unsigned i = 0; i < steps; ++i) {
        plant::MechanicalInput in;
        in.prevState = st;
        in.torqueNm = 0.0;
        in.dtSec = dt;
        st = plant::mechanicalStep(in, p);
    }
    EXPECT_NEAR(st.mechVelocityRadSec, omega0, 1e-9);            // ω 불변
    EXPECT_NEAR(st.mechAngleRad, omega0 * steps * dt, 1e-9);     // θ = ω·t
}

// 5. 전기각 = P·θ_m, [0,2π) 래핑
TEST(MechanicalTest, ElectricalAngleWrap) {
    EXPECT_NEAR(plant::electricalAngleRad(1.0, 4), std::fmod(4.0, 2.0 * kPi), 1e-12);
    EXPECT_NEAR(plant::electricalAngleRad(2.0, 4), 8.0 - 2.0 * kPi, 1e-9);  // 8 > 2π
    const double e = plant::electricalAngleRad(123.456, 7);
    EXPECT_GE(e, 0.0);
    EXPECT_LT(e, 2.0 * kPi);
}

// 6. 방어: J<=0 / dt<=0 → prevState 반환
TEST(MechanicalTest, InvalidParamsReturnsPrevUnchanged) {
    plant::MotorParams p = makeParams();
    plant::MechanicalInput in;
    in.prevState = {0.7, -1.2};
    in.torqueNm = 1.0;
    in.dtSec = 1e-4;

    plant::MotorParams badJ = p; badJ.inertiaKgM2 = 0.0;
    EXPECT_EQ(plant::mechanicalStep(in, badJ).mechVelocityRadSec, in.prevState.mechVelocityRadSec);
    EXPECT_EQ(plant::mechanicalStep(in, badJ).mechAngleRad, in.prevState.mechAngleRad);

    plant::MechanicalInput badDt = in; badDt.dtSec = 0.0;
    EXPECT_EQ(plant::mechanicalStep(badDt, p).mechAngleRad, in.prevState.mechAngleRad);
}
