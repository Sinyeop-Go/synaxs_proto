/**
 * @file    test_cascade.cpp
 * @author  sinyeop-go (tigergo98@gmail.com)
 * @brief   속도·위치 캐스케이드 제어 테스트 (feat-cascade-loops)
 * @version 0.1
 * @date    2026-06-17
 * @copyright Copyright (c) 2026
 *
 * 검증: 속도 루프 추종 / 부하 외란 억제 / 위치 캐스케이드 수렴+정착.
 */
#include <cstdint>
#include <vector>

#include "gtest/gtest.h"

#include "sim_bridge.hpp"
#include "sim_loop.hpp"
#include "imotorplant.hpp"
#include "motor_presets.hpp"
#include "pmsm_plant.hpp"

namespace {

constexpr double kVdc   = 24.0;
constexpr float  kKpCur = 2.0f;
constexpr float  kKiCur = 200.0f;
constexpr float  kTs    = 62.5e-6f;
constexpr double kDtSec = 62.5e-6;

// 속도/위치 루프 게인 (플랜트: J=1e-3, B=1e-2, Kt=1.5·P·λm=0.6)
constexpr float kSpeedKp    = 0.05f;
constexpr float kSpeedKi    = 5.0f;
constexpr float kSpeedLimit = 5.0f;    // 최대 i_q [A]
constexpr float kPosKp      = 20.0f;
constexpr float kPosKi      = 0.0f;    // 위치는 P 주체
constexpr float kPosLimit   = 50.0f;   // 최대 속도 [rad/s]

}  // namespace

TEST(Cascade, VelocityLoopTracksTarget) {
    const plant::MotorParams params = plant::spmsmPreset();
    plant::PmsmPlant plantModel;
    sim::SimBridge bridge(kKpCur, kKiCur, kTs, params.polePairs, kVdc);
    bridge.configureSpeedLoop(kSpeedKp, kSpeedKi, kSpeedLimit);
    bridge.setMode(DRIVE_MODE_VELOCITY);
    bridge.setTargetVelocity(20.0);

    sim::SimConfig config;
    config.stepCount = 8000;   // 0.5 s
    config.dtSec     = kDtSec;

    const std::vector<sim::SimSample> samples =
        sim::runSimLoop(plantModel, params, config, std::ref(bridge));
    ASSERT_EQ(samples.size(), config.stepCount);

    EXPECT_NEAR(samples.back().output.mechVelocityRadSec, 20.0, 1.0);
}

TEST(Cascade, VelocityLoopRejectsLoad) {
    const plant::MotorParams params = plant::spmsmPreset();
    plant::PmsmPlant plantModel;
    plantModel.reset(params);
    plantModel.setLoadTorque(0.1);  // 일정 부하 토크 [N·m]

    sim::SimBridge bridge(kKpCur, kKiCur, kTs, params.polePairs, kVdc);
    bridge.configureSpeedLoop(kSpeedKp, kSpeedKi, kSpeedLimit);
    bridge.setMode(DRIVE_MODE_VELOCITY);
    bridge.setTargetVelocity(20.0);

    plant::PlantOutput out{};
    double tSec = 0.0;
    for (unsigned i = 0; i < 8000; ++i) {
        out = plantModel.step(bridge(i, tSec, out), kDtSec);
        tSec += kDtSec;
    }
    // 적분기가 부하를 보상 → 목표 부근 유지
    EXPECT_NEAR(out.mechVelocityRadSec, 20.0, 1.5);
}

TEST(Cascade, PositionLoopReachesTarget) {
    const plant::MotorParams params = plant::spmsmPreset();
    plant::PmsmPlant plantModel;
    sim::SimBridge bridge(kKpCur, kKiCur, kTs, params.polePairs, kVdc);
    bridge.configureSpeedLoop(kSpeedKp, kSpeedKi, kSpeedLimit);
    bridge.configurePositionLoop(kPosKp, kPosKi, kPosLimit);
    bridge.setMode(DRIVE_MODE_POSITION);
    bridge.setTargetPosition(3.0);  // 3 rad

    sim::SimConfig config;
    config.stepCount = 16000;  // 1.0 s
    config.dtSec     = kDtSec;

    const std::vector<sim::SimSample> samples =
        sim::runSimLoop(plantModel, params, config, std::ref(bridge));
    ASSERT_EQ(samples.size(), config.stepCount);

    EXPECT_NEAR(samples.back().output.mechAngleRad, 3.0, 0.1);        // 목표 위치 수렴
    EXPECT_NEAR(samples.back().output.mechVelocityRadSec, 0.0, 0.5);  // 정착(속도 0)
}

// DS402 통합: 시동 시퀀스(Operation Enabled)를 거쳐야만 게이트가 열려 모터가 구동된다.
TEST(Ds402Integration, MotorDrivesOnlyAfterEnableSequence) {
    const plant::MotorParams params = plant::spmsmPreset();
    plant::PmsmPlant plantModel;
    plantModel.reset(params);

    sim::SimBridge bridge(kKpCur, kKiCur, kTs, params.polePairs, kVdc);
    bridge.configureSpeedLoop(kSpeedKp, kSpeedKi, kSpeedLimit);
    bridge.setMode(DRIVE_MODE_VELOCITY);
    bridge.setTargetVelocity(20.0);

    plant::PlantOutput out{};
    double tSec = 0.0;
    unsigned tick = 0;
    auto runFrame = [&]() {
        for (unsigned k = 0; k < 320; ++k) {
            out = plantModel.step(bridge(tick, tSec, out), kDtSec);
            tSec += kDtSec;
            ++tick;
        }
    };

    // (1) enable 시퀀스 없이 백그라운드만 → FSM Switch On Disabled → 게이트 OFF → 무구동
    for (unsigned frame = 0; frame < 50; ++frame) {
        bridge.backgroundStep();  // 게이트 권위 제어(여기선 OFF)
        runFrame();
    }
    EXPECT_NEAR(out.mechVelocityRadSec, 0.0, 0.5);

    // (2) Statusword 보고 Controlword 발행(마스터 모사) → Operation Enabled 진입 → 구동
    for (unsigned frame = 0; frame < 200; ++frame) {
        const uint16_t sw = bridge.getStatusword();
        uint16_t cw;
        if (sw == 0x0040U)      cw = 0x0006U;   // Switch On Disabled → Shutdown
        else if (sw == 0x0031U) cw = 0x0007U;   // Ready → Switch On
        else if (sw == 0x0033U) cw = 0x000FU;   // Switched On → Enable Operation
        else                    cw = 0x000FU;   // Operation Enabled 유지
        bridge.setControlword(cw);
        bridge.backgroundStep();
        runFrame();
    }
    EXPECT_NEAR(out.mechVelocityRadSec, 20.0, 1.5);  // 게이트 열려 추종
}
