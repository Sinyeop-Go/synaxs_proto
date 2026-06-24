/**
 * @file    test_drive_scheduler.cpp
 * @author  sinyeop-go (tigergo98@gmail.com)
 * @brief   멀티레이트 스케줄러(DriveScheduler) + dt 안정성 경계 테스트 (feat-discrete-timing M4)
 * @version 0.1
 * @date    2026-06-17
 * @copyright Copyright (c) 2026
 *
 * 검증: 62.5μs 기본 박동 + ÷2(속도)/÷4(위치) 데시메이션 케이던스 / NULL hook 안전 /
 *       위치→속도 외측 순서 / Forward Euler dt 안정 경계(안정 vs 발산).
 */
#include <cmath>

#include "gtest/gtest.h"

extern "C" {
#include "drive_scheduler.h"
#include "drive_core.h"
}

#include "pmsm_dq.hpp"
#include "motor_presets.hpp"

namespace {

unsigned g_speedCount    = 0;
unsigned g_positionCount = 0;
int      g_seq[8]        = {0};   // 호출 순서 기록(1=position, 2=speed)
unsigned g_seqLen        = 0;

void resetCounters() {
    g_speedCount = 0;
    g_positionCount = 0;
    g_seqLen = 0;
}

extern "C" void countSpeed(DriveCore_t*) {
    ++g_speedCount;
    if (g_seqLen < 8) g_seq[g_seqLen++] = 2;
}
extern "C" void countPosition(DriveCore_t*) {
    ++g_positionCount;
    if (g_seqLen < 8) g_seq[g_seqLen++] = 1;
}

}  // namespace

TEST(DriveScheduler, CadenceDecimation) {
    resetCounters();
    DriveCore_t core;
    DriveCore_Init(&core, 2.0f, 200.0f, 62.5e-6f, 4);

    core.mode = DRIVE_MODE_POSITION;       // 케이던스 검증: 위치·속도 루프 둘 다 활성

    DriveScheduler_t sched;
    DriveScheduler_Init(&sched, &core, /*speedDiv=*/2, /*positionDiv=*/4);
    sched.speedLoopHook    = countSpeed;
    sched.positionLoopHook = countPosition;

    for (unsigned i = 0; i < 16; ++i) {
        DriveScheduler_Tick(&sched);
    }

    EXPECT_EQ(sched.tickCounter, 16u);     // 전류 = 매 박동 = 16
    EXPECT_EQ(g_speedCount, 8u);           // ÷2 → 8
    EXPECT_EQ(g_positionCount, 4u);        // ÷4 → 4
}

TEST(DriveScheduler, NullHooksSafe) {
    DriveCore_t core;
    DriveCore_Init(&core, 2.0f, 200.0f, 62.5e-6f, 4);

    DriveScheduler_t sched;
    DriveScheduler_Init(&sched, &core, 2, 4);
    // hook NULL 유지

    for (unsigned i = 0; i < 5; ++i) {
        DriveScheduler_Tick(&sched);  // 크래시 없어야 함
    }
    EXPECT_EQ(sched.tickCounter, 5u);
}

TEST(DriveScheduler, PositionBeforeSpeedOrder) {
    resetCounters();
    DriveCore_t core;
    DriveCore_Init(&core, 2.0f, 200.0f, 62.5e-6f, 4);

    core.mode = DRIVE_MODE_POSITION;       // 위치·속도 둘 다 활성

    DriveScheduler_t sched;
    DriveScheduler_Init(&sched, &core, 2, 4);
    sched.speedLoopHook    = countSpeed;
    sched.positionLoopHook = countPosition;

    DriveScheduler_Tick(&sched);  // 박동 0: 위치·속도 둘 다 실행

    ASSERT_EQ(g_seqLen, 2u);
    EXPECT_EQ(g_seq[0], 1);  // position 먼저
    EXPECT_EQ(g_seq[1], 2);  // speed 다음
}

/* ── 런타임 모드 전환 (feat-mode-switching A안) ──────────────────────── */

// 기본 mode=CURRENT 면 훅을 등록해도 외측 루프가 게이팅되어 안 돈다.
TEST(DriveSchedulerMode, CurrentModeGatesOuterLoops) {
    resetCounters();
    DriveCore_t core;
    DriveCore_Init(&core, 2.0f, 200.0f, 62.5e-6f, 4);
    EXPECT_EQ(core.mode, DRIVE_MODE_CURRENT);  // 부팅 기본값

    DriveScheduler_t sched;
    DriveScheduler_Init(&sched, &core, 2, 4);
    sched.speedLoopHook    = countSpeed;
    sched.positionLoopHook = countPosition;

    for (unsigned i = 0; i < 16; ++i) {
        DriveScheduler_Tick(&sched);
    }
    EXPECT_EQ(sched.tickCounter, 16u);   // 전류는 매 박동
    EXPECT_EQ(g_speedCount, 0u);         // 속도 게이팅 OFF
    EXPECT_EQ(g_positionCount, 0u);      // 위치 게이팅 OFF
}

// mode=VELOCITY 면 속도+전류만, 위치 훅이 등록돼 있어도 위치는 안 돈다.
TEST(DriveSchedulerMode, VelocityModeRunsSpeedNotPosition) {
    resetCounters();
    DriveCore_t core;
    DriveCore_Init(&core, 2.0f, 200.0f, 62.5e-6f, 4);
    core.mode = DRIVE_MODE_VELOCITY;

    DriveScheduler_t sched;
    DriveScheduler_Init(&sched, &core, 2, 4);
    sched.speedLoopHook    = countSpeed;
    sched.positionLoopHook = countPosition;

    for (unsigned i = 0; i < 16; ++i) {
        DriveScheduler_Tick(&sched);
    }
    EXPECT_EQ(g_speedCount, 8u);         // ÷2
    EXPECT_EQ(g_positionCount, 0u);      // 위치 게이팅 OFF
}

// mode=POSITION 이면 위치+속도+전류 모두 각자 분주율로 돈다.
TEST(DriveSchedulerMode, PositionModeRunsAll) {
    resetCounters();
    DriveCore_t core;
    DriveCore_Init(&core, 2.0f, 200.0f, 62.5e-6f, 4);
    core.mode = DRIVE_MODE_POSITION;

    DriveScheduler_t sched;
    DriveScheduler_Init(&sched, &core, 2, 4);
    sched.speedLoopHook    = countSpeed;
    sched.positionLoopHook = countPosition;

    for (unsigned i = 0; i < 16; ++i) {
        DriveScheduler_Tick(&sched);
    }
    EXPECT_EQ(g_speedCount, 8u);         // ÷2
    EXPECT_EQ(g_positionCount, 4u);      // ÷4
}

// SetMode 는 새로 활성화되는 외측 루프의 적분기를 리셋한다(windup 제거).
TEST(DriveCoreMode, SetModeResetsOuterIntegrators) {
    DriveCore_t core;
    DriveCore_Init(&core, 2.0f, 200.0f, 62.5e-6f, 4);
    DriveCore_InitSpeedLoop(&core, 0.05f, 5.0f, 5.0f, 125e-6f);

    // 와인드업 모사: 적분기에 값 주입
    core.pidSpeed.integral    = 4.2f;
    core.pidSpeed.prev_error  = 1.0f;

    DriveCore_SetMode(&core, DRIVE_MODE_VELOCITY);

    EXPECT_FLOAT_EQ(core.pidSpeed.integral, 0.0f);
    EXPECT_FLOAT_EQ(core.pidSpeed.prev_error, 0.0f);
}

// SetMode 는 새 모드에서 활성화되는 외측 루프의 목표를 현재 측정값으로 씨딩한다(무충격).
TEST(DriveCoreMode, SetModeSeedsTargetsToMeasurement) {
    DriveCore_t core;
    DriveCore_Init(&core, 2.0f, 200.0f, 62.5e-6f, 4);

    core.snapMechAngleRad  = 1.23f;
    core.snapMechVelRadSec = 4.56f;

    // POSITION 은 위치+속도 둘 다 활성 → 둘 다 씨딩
    DriveCore_SetMode(&core, DRIVE_MODE_POSITION);
    EXPECT_FLOAT_EQ(core.targetPositionRad, 1.23f);
    EXPECT_FLOAT_EQ(core.targetVelocityRadSec, 4.56f);
    EXPECT_EQ(core.mode, DRIVE_MODE_POSITION);

    // VELOCITY 는 속도만 활성 → 속도만 씨딩
    core.targetVelocityRadSec = 0.0f;
    core.snapMechVelRadSec    = 7.89f;
    DriveCore_SetMode(&core, DRIVE_MODE_VELOCITY);
    EXPECT_FLOAT_EQ(core.targetVelocityRadSec, 7.89f);

    // CURRENT 는 토크 지령 0으로
    core.targetIqAmp = 3.0f;
    DriveCore_SetMode(&core, DRIVE_MODE_CURRENT);
    EXPECT_FLOAT_EQ(core.targetIqAmp, 0.0f);
}

// 정지 상태(스냅샷 0)에서 VELOCITY→POSITION 전환 후 한 박동: 토크 지령 폭주 없음.
TEST(DriveCoreMode, BumplessSwitchNoTorqueJumpAtStandstill) {
    DriveCore_t core;
    DriveCore_Init(&core, 2.0f, 200.0f, 62.5e-6f, 4);
    DriveCore_InitSpeedLoop(&core, 0.05f, 5.0f, 5.0f, 125e-6f);
    DriveCore_InitPositionLoop(&core, 20.0f, 0.0f, 50.0f, 250e-6f);

    DriveScheduler_t sched;
    DriveScheduler_Init(&sched, &core, 2, 4);
    sched.speedLoopHook    = DriveCore_SpeedLoopHook;
    sched.positionLoopHook = DriveCore_PositionLoopHook;

    // 정지 상태 속도모드로 몇 박동
    DriveCore_SetMode(&core, DRIVE_MODE_VELOCITY);
    DriveCore_SetTargetVelocity(&core, 0.0f);
    for (unsigned i = 0; i < 8; ++i) DriveScheduler_Tick(&sched);

    // 무충격 전환 후 한 박동 — 정지(스냅샷 0)라 오차 0 → 토크 지령 ~0
    DriveCore_SetMode(&core, DRIVE_MODE_POSITION);
    DriveScheduler_Tick(&sched);

    EXPECT_NEAR(core.targetIqAmp, 0.0f, 1e-3f);
}

/* ── Forward Euler dt 안정 경계 (M4 핵심 학습 박제) ───────────────────── */

TEST(DiscreteTiming, DtStabilityBoundary) {
    const plant::MotorParams params = plant::spmsmPreset();  // R=1, L=0.01 → 안정한계 2L/R=20ms

    // 회전자 클램프(ω_e=0), q축 1V 스텝 인가 → i_q = v/R = 1A 로 수렴해야(안정)
    auto runDq = [&](double dtSec, unsigned steps) {
        plant::PmsmDqState st{};
        for (unsigned i = 0; i < steps; ++i) {
            plant::PmsmDqInput in;
            in.prevState       = st;
            in.voltageDqVolt   = plant::Dq{0.0, 1.0};
            in.omegaElecRadSec = 0.0;
            in.dtSec           = dtSec;
            st = plant::pmsmDqStep(in, params).state;
        }
        return st.iqAmp;
    };

    // 안정: 62.5μs (≪ 20ms) → 1A 근처 유계 수렴
    const double iqStable = runDq(62.5e-6, 2000);
    EXPECT_NEAR(iqStable, 1.0, 0.05);

    // 발산: 30ms (> 2L/R=20ms) → |i_q| 폭발
    const double iqUnstable = runDq(30e-3, 50);
    EXPECT_GT(std::fabs(iqUnstable), 1e3);
}
