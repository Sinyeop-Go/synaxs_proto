#include <gtest/gtest.h>

#include <cmath>

#include "pmsm_dq.hpp"

namespace {

// 비돌극(SPMSM) 기본 파라미터: Ld=Lq
plant::MotorParams makeSpmsmParams() {
    plant::MotorParams p;
    p.resistanceOhm    = 1.0;    // R
    p.inductanceDhenry = 0.01;   // Ld
    p.inductanceQhenry = 0.01;   // Lq (=Ld)
    p.fluxWb           = 0.1;    // λm
    p.polePairs        = 4;      // P
    return p;
}

// 돌극(IPMSM) 파라미터: Ld≠Lq
plant::MotorParams makeSalientParams() {
    plant::MotorParams p = makeSpmsmParams();
    p.inductanceDhenry = 0.008;  // Ld
    p.inductanceQhenry = 0.012;  // Lq
    return p;
}

}  // namespace

// 1. 0 상태에서 한 스텝: i_d=dt·v_d/Ld, i_q=dt·(v_q-ω_e·λm)/Lq (back-EMF 포함)
TEST(PmsmDqTest, SingleStepFromZeroMatchesAnalytic) {
    const plant::MotorParams p = makeSpmsmParams();
    plant::PmsmDqInput in;
    in.prevState = {0.0, 0.0};
    in.voltageDqVolt = {2.0, 3.0};      // v_d=2, v_q=3
    in.omegaElecRadSec = 50.0;          // ω_e
    in.dtSec = 1e-5;

    const plant::PmsmDqStepResult r = plant::pmsmDqStep(in, p);

    const double expId = in.dtSec * (in.voltageDqVolt.d / p.inductanceDhenry);
    const double expIq = in.dtSec * ((in.voltageDqVolt.q - in.omegaElecRadSec * p.fluxWb) /
                                     p.inductanceQhenry);
    EXPECT_NEAR(r.state.idAmp, expId, 1e-12);
    EXPECT_NEAR(r.state.iqAmp, expIq, 1e-12);
}

// 2. speed coupling 부호: 비-0 prev, v=0, ω_e=w 한 스텝
TEST(PmsmDqTest, SpeedCouplingCrossTermSigns) {
    const plant::MotorParams p = makeSpmsmParams();
    const double a = 1.5;   // prev i_d
    const double b = -0.8;  // prev i_q
    const double w = 30.0;  // ω_e

    plant::PmsmDqInput in;
    in.prevState = {a, b};
    in.voltageDqVolt = {0.0, 0.0};
    in.omegaElecRadSec = w;
    in.dtSec = 1e-5;

    const plant::PmsmDqStepResult r = plant::pmsmDqStep(in, p);

    const double didt = (-p.resistanceOhm * a + w * p.inductanceQhenry * b) / p.inductanceDhenry;
    const double diqt = (-p.resistanceOhm * b - w * p.inductanceDhenry * a -
                         w * p.fluxWb) / p.inductanceQhenry;
    EXPECT_NEAR(r.state.idAmp, a + in.dtSec * didt, 1e-12);
    EXPECT_NEAR(r.state.iqAmp, b + in.dtSec * diqt, 1e-12);
}

// 3. 회전자 클램프(ω_e=0) step v_d → 1차 응답: 정상상태 v_d/R, t=τ에서 0.632·v_d/R
TEST(PmsmDqTest, FirstOrderResponseRotorClamped) {
    const plant::MotorParams p = makeSpmsmParams();
    const double vd = 2.0;
    const double dt = 1e-5;
    const double tau = p.inductanceDhenry / p.resistanceOhm;  // L/R = 0.01s
    const double steady = vd / p.resistanceOhm;               // v_d/R = 2.0 A

    plant::PmsmDqState st{0.0, 0.0};
    const unsigned stepsToTau = static_cast<unsigned>(tau / dt);  // 1000

    // t=τ 까지 적분
    for (unsigned i = 0; i < stepsToTau; ++i) {
        plant::PmsmDqInput in;
        in.prevState = st;
        in.voltageDqVolt = {vd, 0.0};
        in.omegaElecRadSec = 0.0;
        in.dtSec = dt;
        st = plant::pmsmDqStep(in, p).state;
    }
    EXPECT_NEAR(st.idAmp, 0.6321 * steady, 0.02 * steady);  // 1차 응답 63.2%
    EXPECT_NEAR(st.iqAmp, 0.0, 1e-9);                        // q축은 무여기

    // 정상상태(t=5τ)까지 추가 적분
    for (unsigned i = 0; i < 4 * stepsToTau; ++i) {
        plant::PmsmDqInput in;
        in.prevState = st;
        in.voltageDqVolt = {vd, 0.0};
        in.omegaElecRadSec = 0.0;
        in.dtSec = dt;
        st = plant::pmsmDqStep(in, p).state;
    }
    EXPECT_NEAR(st.idAmp, steady, 0.01 * steady);
}

// 4. 토크식: SPMSM(Ld=Lq) = 1.5P·λm·iq ; salient(Ld≠Lq) 릴럭턴스 항 포함
TEST(PmsmDqTest, TorqueEquationSalientAndNonSalient) {
    const plant::PmsmDqState cur{2.0, 3.0};  // i_d=2, i_q=3

    const plant::MotorParams sp = makeSpmsmParams();
    const double expSpmsm = 1.5 * sp.polePairs * sp.fluxWb * cur.iqAmp;
    EXPECT_NEAR(plant::pmsmTorqueNm(cur, sp), expSpmsm, 1e-12);

    const plant::MotorParams il = makeSalientParams();
    const double expSalient = 1.5 * il.polePairs *
        (il.fluxWb * cur.iqAmp +
         (il.inductanceDhenry - il.inductanceQhenry) * cur.idAmp * cur.iqAmp);
    EXPECT_NEAR(plant::pmsmTorqueNm(cur, il), expSalient, 1e-12);
}

// 5. 방어: Ld<=0 / Lq<=0 / dt<=0 → 적분 없이 prevState 반환
TEST(PmsmDqTest, InvalidParamsReturnsPrevUnchanged) {
    plant::MotorParams p = makeSpmsmParams();
    plant::PmsmDqInput in;
    in.prevState = {0.5, -0.5};
    in.voltageDqVolt = {10.0, 10.0};
    in.omegaElecRadSec = 100.0;
    in.dtSec = 1e-5;

    plant::MotorParams badLd = p; badLd.inductanceDhenry = 0.0;
    EXPECT_EQ(plant::pmsmDqStep(in, badLd).state.idAmp, in.prevState.idAmp);
    EXPECT_EQ(plant::pmsmDqStep(in, badLd).state.iqAmp, in.prevState.iqAmp);

    plant::MotorParams badLq = p; badLq.inductanceQhenry = -0.01;
    EXPECT_EQ(plant::pmsmDqStep(in, badLq).state.iqAmp, in.prevState.iqAmp);

    plant::PmsmDqInput badDt = in; badDt.dtSec = 0.0;
    EXPECT_EQ(plant::pmsmDqStep(badDt, p).state.idAmp, in.prevState.idAmp);
}
