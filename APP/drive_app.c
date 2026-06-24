/**
 * @file    drive_app.c
 * @author  sinyeop-go (tigergo98@gmail.com)
 * @brief   드라이브 펌웨어 애플리케이션 계층 구현 (순수 C, 시뮬/MCU 공유)
 * @version 0.1
 * @date    2026-06-18
 * @copyright Copyright (c) 2026
 */

/*------------------------------------------------------------------------------
------    Includes
------------------------------------------------------------------------------*/
#include "drive_app.h"

#include <stddef.h>

/*------------------------------------------------------------------------------
------    Defines and Types
------------------------------------------------------------------------------*/
#define DRIVE_APP_STANDSTILL_EPS_RADSEC 0.5f  ///< Quick Stop 정지 판정 속도 임계 [rad/s]

/*------------------------------------------------------------------------------
------    Private Functions
------------------------------------------------------------------------------*/
/** @brief DS402 Modes of Operation 코드 → DriveMode_t 매핑(지원 시 true). */
static bool mapModeOfOperation(int8_t modeOfOp, DriveMode_t* pOut) {
    switch (modeOfOp) {
        case 1:  case 8:  *pOut = DRIVE_MODE_POSITION; return true;  // PP, CSP
        case 3:  case 9:  *pOut = DRIVE_MODE_VELOCITY; return true;  // PV, CSV
        case 4:  case 10: *pOut = DRIVE_MODE_CURRENT;  return true;  // TQ, CST
        default: return false;
    }
}

/*------------------------------------------------------------------------------
------    Global Functions
------------------------------------------------------------------------------*/
void DriveApp_Init(DriveApp_t* pApp, DriveBindDriversFn bindDrivers,
                   float curGainKp, float curGainKi,
                   float samplingTimeSec, unsigned polePairs) {
    if (pApp == NULL) {
        return;
    }
    // 1) 코어(정책·제어기) 초기화
    DriveCore_Init(&pApp->core, curGainKp, curGainKi, samplingTimeSec, polePairs);
    // 2) DAL 디바이스 드라이버 등록(플랫폼: mock 또는 HAL) + 활성화
    if (bindDrivers != NULL) {
        bindDrivers(&pApp->core);
    }
    // 3) 멀티레이트 스케줄러 초기화 (속도 ÷2=8kHz, 위치 ÷4=4kHz)
    DriveScheduler_Init(&pApp->scheduler, &pApp->core, 2U, 4U);
    // 4) DS402 전원/구동 상태머신 초기화(Not Ready → 백그라운드가 Switch On Disabled 로 진입)
    Ds402_Init(&pApp->ds402);
}

void DriveApp_ConfigureSpeedLoop(DriveApp_t* pApp, float gainKp, float gainKi, float limitIqAmp) {
    if (pApp == NULL) {
        return;
    }
    const float loopTsSec = pApp->core.samplingTimeSec * (float)pApp->scheduler.speedDivider;
    DriveCore_InitSpeedLoop(&pApp->core, gainKp, gainKi, limitIqAmp, loopTsSec);
    pApp->scheduler.speedLoopHook = DriveCore_SpeedLoopHook;
}

void DriveApp_ConfigurePositionLoop(DriveApp_t* pApp, float gainKp, float gainKi, float limitVelRadSec) {
    if (pApp == NULL) {
        return;
    }
    const float loopTsSec = pApp->core.samplingTimeSec * (float)pApp->scheduler.positionDivider;
    DriveCore_InitPositionLoop(&pApp->core, gainKp, gainKi, limitVelRadSec, loopTsSec);
    pApp->scheduler.positionLoopHook = DriveCore_PositionLoopHook;
}

void DriveApp_SetTargetCurrent(DriveApp_t* pApp, float targetIdAmp, float targetIqAmp) {
    if (pApp != NULL) {
        DriveCore_SetTargetCurrent(&pApp->core, targetIdAmp, targetIqAmp);
    }
}

void DriveApp_SetTargetVelocity(DriveApp_t* pApp, float targetVelocityRadSec) {
    if (pApp != NULL) {
        DriveCore_SetTargetVelocity(&pApp->core, targetVelocityRadSec);
    }
}

void DriveApp_SetTargetPosition(DriveApp_t* pApp, float targetPositionRad) {
    if (pApp != NULL) {
        DriveCore_SetTargetPosition(&pApp->core, targetPositionRad);
    }
}

void DriveApp_SetMode(DriveApp_t* pApp, DriveMode_t mode) {
    if (pApp != NULL) {
        DriveCore_SetMode(&pApp->core, mode);
    }
}

void DriveApp_SetControlword(DriveApp_t* pApp, uint16_t controlword) {
    if (pApp != NULL) {
        Ds402_SetControlword(&pApp->ds402, controlword);
    }
}

uint16_t DriveApp_GetStatusword(const DriveApp_t* pApp) {
    return (pApp != NULL) ? Ds402_Statusword(&pApp->ds402) : 0U;
}

void DriveApp_SetModeOfOperation(DriveApp_t* pApp, int8_t modeOfOperation) {
    if (pApp == NULL) {
        return;
    }
    pApp->ds402.modeOfOperation = modeOfOperation;
    DriveMode_t driveMode;
    if (mapModeOfOperation(modeOfOperation, &driveMode)) {
        DriveCore_SetMode(&pApp->core, driveMode);
        pApp->ds402.modeOfOperationDisplay = modeOfOperation;  // 0x6061 = 실제 적용
    }
}

void DriveApp_OnAdcEoc(DriveApp_t* pApp) {
    if (pApp == NULL) {
        return;
    }
    // 센서 snap → 위치제어 → 속도제어 → 토크(전류)제어 → PWM 듀티 출력
    DriveScheduler_Tick(&pApp->scheduler);
}

void DriveApp_BackgroundStep(DriveApp_t* pApp) {
    if (pApp == NULL) {
        return;
    }

    // 보호·정지 이벤트를 추상화해 FSM에 주입(하드웨어 비의존).
    float speedAbs = pApp->core.snapMechVelRadSec;
    if (speedAbs < 0.0f) {
        speedAbs = -speedAbs;
    }
    Ds402Inputs_t inputs;
    inputs.faultPresent      = pApp->core.protectionTripped;
    inputs.quickStopComplete = (speedAbs < DRIVE_APP_STANDSTILL_EPS_RADSEC);

    Ds402_Update(&pApp->ds402, &inputs);

    // 급정지 중이면 속도 0 지령으로 능동 감속.
    if (Ds402_QuickStopActive(&pApp->ds402)) {
        DriveCore_SetTargetVelocity(&pApp->core, 0.0f);
    }

    // FSM이 게이트 출력을 권위적으로 제어(Operation Enabled에서만 구동).
    if (Ds402_PowerStageEnabled(&pApp->ds402)) {
        (void)GateDriver_Enable(&pApp->core.gateDriver);
    } else {
        (void)GateDriver_Disable(&pApp->core.gateDriver);
    }
}
/**< end of file */
