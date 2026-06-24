/**
 * @file    test_ds402.cpp
 * @author  sinyeop-go (tigergo98@gmail.com)
 * @brief   DS402(CiA 402) 상태머신 + Modes of Operation 매핑 테스트 (feat-ds402-fsm)
 * @version 0.1
 * @date    2026-06-24
 * @copyright Copyright (c) 2026
 *
 * 검증: 부팅 자동천이 / 표준 시동 시퀀스+Statusword / Disable Voltage / Quick Stop(감속→정지) /
 *       Fault 진입·리셋(에지·고장해소 조건) / PowerStageEnabled 게이팅 / 0x6060→DriveMode 매핑.
 */
#include "gtest/gtest.h"

extern "C" {
#include "drive_ds402.h"
#include "drive_app.h"
}

namespace {

// 무고장·운전 중(미정지) 기본 입력
const Ds402Inputs_t kRunning  = { /*faultPresent=*/false, /*quickStopComplete=*/false };
const Ds402Inputs_t kStopped  = { /*faultPresent=*/false, /*quickStopComplete=*/true  };
const Ds402Inputs_t kFault    = { /*faultPresent=*/true,  /*quickStopComplete=*/false };

// 표준 시동 시퀀스로 Operation Enabled 까지 진입
void enableSequence(Ds402_t* fsm) {
    Ds402_Update(fsm, &kRunning);                       // Not Ready → Switch On Disabled
    Ds402_SetControlword(fsm, 0x0006U);                 // Shutdown
    Ds402_Update(fsm, &kRunning);                       // → Ready to Switch On
    Ds402_SetControlword(fsm, 0x0007U);                 // Switch On
    Ds402_Update(fsm, &kRunning);                       // → Switched On
    Ds402_SetControlword(fsm, 0x000FU);                 // Enable Operation
    Ds402_Update(fsm, &kRunning);                       // → Operation Enabled
}

}  // namespace

TEST(Ds402, BootReachesSwitchOnDisabled) {
    Ds402_t fsm;
    Ds402_Init(&fsm);
    EXPECT_EQ(fsm.state, DS402_STATE_NOT_READY_TO_SWITCH_ON);

    Ds402_Update(&fsm, &kRunning);  // 자동 천이
    EXPECT_EQ(fsm.state, DS402_STATE_SWITCH_ON_DISABLED);
    EXPECT_EQ(Ds402_Statusword(&fsm), 0x0040U);
}

TEST(Ds402, StandardEnableSequenceWithStatuswords) {
    Ds402_t fsm;
    Ds402_Init(&fsm);

    Ds402_Update(&fsm, &kRunning);
    EXPECT_EQ(Ds402_Statusword(&fsm), 0x0040U);          // Switch On Disabled

    Ds402_SetControlword(&fsm, 0x0006U);                 // Shutdown
    Ds402_Update(&fsm, &kRunning);
    EXPECT_EQ(fsm.state, DS402_STATE_READY_TO_SWITCH_ON);
    EXPECT_EQ(Ds402_Statusword(&fsm), 0x0031U);

    Ds402_SetControlword(&fsm, 0x0007U);                 // Switch On
    Ds402_Update(&fsm, &kRunning);
    EXPECT_EQ(fsm.state, DS402_STATE_SWITCHED_ON);
    EXPECT_EQ(Ds402_Statusword(&fsm), 0x0033U);

    Ds402_SetControlword(&fsm, 0x000FU);                 // Enable Operation
    Ds402_Update(&fsm, &kRunning);
    EXPECT_EQ(fsm.state, DS402_STATE_OPERATION_ENABLED);
    EXPECT_EQ(Ds402_Statusword(&fsm), 0x0037U);
}

TEST(Ds402, DisableVoltageReturnsToSwitchOnDisabled) {
    Ds402_t fsm;
    Ds402_Init(&fsm);
    enableSequence(&fsm);
    ASSERT_EQ(fsm.state, DS402_STATE_OPERATION_ENABLED);

    Ds402_SetControlword(&fsm, 0x0000U);                 // Disable Voltage (bit1=0)
    Ds402_Update(&fsm, &kRunning);
    EXPECT_EQ(fsm.state, DS402_STATE_SWITCH_ON_DISABLED);
}

TEST(Ds402, QuickStopRampThenDisable) {
    Ds402_t fsm;
    Ds402_Init(&fsm);
    enableSequence(&fsm);

    Ds402_SetControlword(&fsm, 0x0002U);                 // Quick Stop (bit2=0,bit1=1)
    Ds402_Update(&fsm, &kRunning);                       // 아직 회전 중
    EXPECT_EQ(fsm.state, DS402_STATE_QUICK_STOP_ACTIVE);
    EXPECT_EQ(Ds402_Statusword(&fsm), 0x0017U);
    EXPECT_TRUE(Ds402_QuickStopActive(&fsm));
    EXPECT_TRUE(Ds402_PowerStageEnabled(&fsm));          // RAMP: 능동 감속 위해 게이트 ON

    Ds402_Update(&fsm, &kStopped);                       // 감속 완료(정지)
    EXPECT_EQ(fsm.state, DS402_STATE_SWITCH_ON_DISABLED);
}

TEST(Ds402, QuickStopDisableDriveOptionImmediate) {
    Ds402_t fsm;
    Ds402_Init(&fsm);
    fsm.quickStopOption = DS402_QUICKSTOP_DISABLE_DRIVE;  // 옵션 확장 경로
    enableSequence(&fsm);

    Ds402_SetControlword(&fsm, 0x0002U);                 // Quick Stop
    Ds402_Update(&fsm, &kRunning);                       // 즉시 차단(감속 없이)
    EXPECT_EQ(fsm.state, DS402_STATE_SWITCH_ON_DISABLED);
}

TEST(Ds402, FaultEntryAndReset) {
    Ds402_t fsm;
    Ds402_Init(&fsm);
    enableSequence(&fsm);

    // 보호 트립 → Fault Reaction → Fault
    Ds402_Update(&fsm, &kFault);
    EXPECT_EQ(fsm.state, DS402_STATE_FAULT_REACTION_ACTIVE);
    EXPECT_EQ(Ds402_Statusword(&fsm), 0x001FU);
    Ds402_Update(&fsm, &kFault);
    EXPECT_EQ(fsm.state, DS402_STATE_FAULT);
    EXPECT_EQ(Ds402_Statusword(&fsm), 0x0008U);
    EXPECT_FALSE(Ds402_PowerStageEnabled(&fsm));

    // 고장 미해소 상태에서 Fault Reset 에지 → 그대로 Fault
    Ds402_SetControlword(&fsm, 0x0080U);                 // bit7=1 (에지)
    Ds402_Update(&fsm, &kFault);
    EXPECT_EQ(fsm.state, DS402_STATE_FAULT);

    // 비트 내렸다(에지 재무장) 고장 해소 후 다시 에지 → Switch On Disabled
    Ds402_SetControlword(&fsm, 0x0000U);
    Ds402_Update(&fsm, &kRunning);
    Ds402_SetControlword(&fsm, 0x0080U);                 // 새 상승에지
    Ds402_Update(&fsm, &kRunning);                       // faultPresent=false
    EXPECT_EQ(fsm.state, DS402_STATE_SWITCH_ON_DISABLED);
}

TEST(Ds402, PowerStageEnabledOnlyInOperation) {
    Ds402_t fsm;
    Ds402_Init(&fsm);

    Ds402_Update(&fsm, &kRunning);                       // Switch On Disabled
    EXPECT_FALSE(Ds402_PowerStageEnabled(&fsm));
    Ds402_SetControlword(&fsm, 0x0006U); Ds402_Update(&fsm, &kRunning);  // Ready
    EXPECT_FALSE(Ds402_PowerStageEnabled(&fsm));
    Ds402_SetControlword(&fsm, 0x0007U); Ds402_Update(&fsm, &kRunning);  // Switched On
    EXPECT_FALSE(Ds402_PowerStageEnabled(&fsm));
    Ds402_SetControlword(&fsm, 0x000FU); Ds402_Update(&fsm, &kRunning);  // Operation Enabled
    EXPECT_TRUE(Ds402_PowerStageEnabled(&fsm));
}

TEST(Ds402, ModeOfOperationMapsToDriveMode) {
    DriveApp_t app;
    DriveApp_Init(&app, /*bindDrivers=*/NULL, 2.0f, 200.0f, 62.5e-6f, 4);

    DriveApp_SetModeOfOperation(&app, 3);   // Profile Velocity
    EXPECT_EQ(app.core.mode, DRIVE_MODE_VELOCITY);
    EXPECT_EQ(app.ds402.modeOfOperationDisplay, 3);

    DriveApp_SetModeOfOperation(&app, 1);   // Profile Position
    EXPECT_EQ(app.core.mode, DRIVE_MODE_POSITION);
    EXPECT_EQ(app.ds402.modeOfOperationDisplay, 1);

    DriveApp_SetModeOfOperation(&app, 4);   // Profile Torque
    EXPECT_EQ(app.core.mode, DRIVE_MODE_CURRENT);
    EXPECT_EQ(app.ds402.modeOfOperationDisplay, 4);

    // 미지원 코드 → 모드 불변, display 도 유지(마지막 적용=4)
    DriveApp_SetModeOfOperation(&app, 99);
    EXPECT_EQ(app.core.mode, DRIVE_MODE_CURRENT);
    EXPECT_EQ(app.ds402.modeOfOperationDisplay, 4);
    EXPECT_EQ(app.ds402.modeOfOperation, 99);
}
