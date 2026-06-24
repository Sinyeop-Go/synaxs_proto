/**
 * @file    test_sim_bridge.cpp
 * @author  sinyeop-go (tigergo98@gmail.com)
 * @brief   시뮬 브리지(SimBridge) — 모든 DAL 경유 FOC 폐루프 단위 테스트 (feat-drive-core-c)
 * @version 0.1
 * @date    2026-06-17
 * @copyright Copyright (c) 2026
 *
 * 검증: 센서 라운드트립(전류×3·엔코더·VDC) / 전 DAL 경유 / DAL 경유 i_q 추종 /
 *       온도 OTP·VDC UVP 보호 시 게이트 차단 → coast.
 */
#include <cmath>
#include <vector>

#include "gtest/gtest.h"

#include "sim_bridge.hpp"
#include "sim_loop.hpp"

#include "imotorplant.hpp"
#include "motor_presets.hpp"
#include "pmsm_plant.hpp"
#include "plant_transform.hpp"

extern "C" {
#include "mocks/mock_gatedriver.h"
}

namespace {

constexpr double kVdc   = 24.0;
constexpr float  kKp    = 2.0f;
constexpr float  kKi    = 200.0f;
constexpr float  kTs    = 62.5e-6f;   // 16kHz 전류 주기 (기본 박동)
constexpr double kDtSec = 62.5e-6;

plant::Dq phaseCurrentsToDq(const plant::PlantOutput& out, unsigned polePairs) {
    const double thetaElec = plant::electricalAngleRad(out.mechAngleRad, polePairs);
    const plant::Uvw       iuvw{out.phaseCurrentUamp, out.phaseCurrentVamp, out.phaseCurrentWamp};
    return plant::park(plant::clarke(iuvw), thetaElec);
}

}  // namespace

/* ── 센서 라운드트립 (물리 → raw 주입 → DAL 복원) ──────────────────────── */

TEST(SimBridgeSensors, CurrentInjectRoundTripPerPhase) {
    const plant::MotorParams params = plant::spmsmPreset();
    sim::SimBridge bridge(kKp, kKi, kTs, params.polePairs, kVdc);

    plant::PlantOutput out{};
    out.phaseCurrentUamp = 1.5;
    out.phaseCurrentVamp = -2.0;
    out.phaseCurrentWamp = 0.5;
    bridge(0, 0.0, out);  // 주입 + ISR 1회

    // 각 채널이 독립적으로 복원되어야 한다
    EXPECT_NEAR(Current_GetCurrent(&bridge.core().phaseCurrent[0]), 1.5f, 0.02f);
    EXPECT_NEAR(Current_GetCurrent(&bridge.core().phaseCurrent[1]), -2.0f, 0.02f);
    EXPECT_NEAR(Current_GetCurrent(&bridge.core().phaseCurrent[2]), 0.5f, 0.02f);
}

TEST(SimBridgeSensors, EncoderInjectRoundTrip) {
    const plant::MotorParams params = plant::spmsmPreset();
    sim::SimBridge bridge(kKp, kKi, kTs, params.polePairs, kVdc);

    plant::PlantOutput out{};
    out.mechAngleRad = 1.0;  // [0,2π) 내
    bridge(0, 0.0, out);

    float pos = 0.0f, vel = 0.0f;
    encoder_get_data(const_cast<encoder_t*>(&bridge.core().encoder), &pos, &vel);
    EXPECT_NEAR(pos, 1.0f, 1e-3f);
}

TEST(SimBridgeSensors, VdcInjectRoundTrip) {
    const plant::MotorParams params = plant::spmsmPreset();
    sim::SimBridge bridge(kKp, kKi, kTs, params.polePairs, kVdc);
    bridge.setDcLinkVoltage(48.0);

    plant::PlantOutput out{};
    bridge(0, 0.0, out);
    EXPECT_NEAR(Vdc_GetVoltage(&bridge.core().vdc), 48.0f, 0.05f);
}

TEST(SimBridgeSensors, AllDalsExercisedEachTick) {
    const plant::MotorParams params = plant::spmsmPreset();
    sim::SimBridge bridge(kKp, kKi, kTs, params.polePairs, kVdc);
    bridge.setTargetCurrent(0.0f, 1.0f);

    plant::PlantOutput out{};
    out.phaseCurrentUamp = 1.0;
    bridge(0, 0.0, out);

    // 입력단 DAL들이 주입값을 반영(readRaw 경유 증명)
    EXPECT_NEAR(Current_GetCurrent(&bridge.core().phaseCurrent[0]), 1.0f, 0.02f);
    EXPECT_NEAR(Vdc_GetVoltage(&bridge.core().vdc), 24.0f, 0.05f);
    EXPECT_NEAR(Temp_GetTemperature(const_cast<TempInterface_t*>(&bridge.core().temp)), 25.0f, 0.2f);
    // 출력단 DAL: 듀티가 캡처됨(리셋 0.5 아님 — 비영 지령이므로 변동)
    const PwmDuty_t d = Mock_GateDriver_GetLastDuty();
    EXPECT_TRUE(d.dutyU != 0.0f || d.dutyV != 0.0f || d.dutyW != 0.0f);
}

/* ── DAL 경유 폐루프 거동 ───────────────────────────────────────────────── */

TEST(SimBridgeLoop, CurrentLoopTracksTargetIqViaDal) {
    const plant::MotorParams params = plant::spmsmPreset();
    plant::PmsmPlant plantModel;
    sim::SimBridge bridge(kKp, kKi, kTs, params.polePairs, kVdc);
    bridge.setTargetCurrent(0.0f, 0.2f);

    sim::SimConfig config;
    config.stepCount = 4800;
    config.dtSec     = kDtSec;

    const std::vector<sim::SimSample> samples =
        sim::runSimLoop(plantModel, params, config, std::ref(bridge));
    ASSERT_EQ(samples.size(), config.stepCount);

    // 잔차(~15%)는 비결합 PI의 dq 교차결합(ω_e·L·i) 외란 — 디커플링 FF는 후속 과제.
    // 추종(0→0.17) 자체는 명확. 양자화 아님(센서 라운드트립 테스트로 별도 검증).
    const plant::Dq idq = phaseCurrentsToDq(samples.back().output, params.polePairs);
    EXPECT_NEAR(idq.q, 0.2, 0.04);
    EXPECT_NEAR(idq.d, 0.0, 0.03);
}

/* ── 보호: 결함 시 게이트 차단 → coast ────────────────────────────────── */

TEST(SimBridgeProtection, OverTempDisablesGate) {
    const plant::MotorParams params = plant::spmsmPreset();
    plant::PmsmPlant plantModel;
    plantModel.reset(params);
    sim::SimBridge bridge(kKp, kKi, kTs, params.polePairs, kVdc);
    bridge.setTargetCurrent(0.0f, 0.3f);

    plant::PlantOutput out{};
    double tSec = 0.0;
    for (unsigned i = 0; i < 2400; ++i) {
        out = plantModel.step(bridge(i, tSec, out), kDtSec);
        tSec += kDtSec;
    }
    const double speedHot = out.mechVelocityRadSec;
    ASSERT_GT(speedHot, 1.0);

    bridge.setTemperature(130.0);  // OTP(>120°C) 유발
    for (unsigned i = 2400; i < 4800; ++i) {
        out = plantModel.step(bridge(i, tSec, out), kDtSec);
        tSec += kDtSec;
    }
    EXPECT_TRUE(bridge.core().protectionTripped);
    EXPECT_FALSE(bridge.core().gateDriver.isGateEnabled);
    EXPECT_LT(out.mechVelocityRadSec, speedHot);  // coast
}

TEST(SimBridgeProtection, UnderVoltageDisablesGate) {
    const plant::MotorParams params = plant::spmsmPreset();
    plant::PmsmPlant plantModel;
    plantModel.reset(params);
    sim::SimBridge bridge(kKp, kKi, kTs, params.polePairs, kVdc);
    bridge.setTargetCurrent(0.0f, 0.3f);

    plant::PlantOutput out{};
    double tSec = 0.0;
    for (unsigned i = 0; i < 2400; ++i) {
        out = plantModel.step(bridge(i, tSec, out), kDtSec);
        tSec += kDtSec;
    }
    const double speedBefore = out.mechVelocityRadSec;
    ASSERT_GT(speedBefore, 1.0);

    bridge.setDcLinkVoltage(5.0);  // UVP(<10V) 유발
    for (unsigned i = 2400; i < 4800; ++i) {
        out = plantModel.step(bridge(i, tSec, out), kDtSec);
        tSec += kDtSec;
    }
    EXPECT_TRUE(bridge.core().protectionTripped);
    EXPECT_FALSE(bridge.core().gateDriver.isGateEnabled);
    EXPECT_LT(out.mechVelocityRadSec, speedBefore);  // coast
}
