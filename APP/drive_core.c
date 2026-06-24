/**
 * @file    drive_core.c
 * @author  sinyeop-go (tigergo98@gmail.com)
 * @brief   드라이브 코어 구현 — 모든 DAL 경유 FOC 전류 ISR (순수 C)
 * @version 0.1
 * @date    2026-06-17
 * @copyright Copyright (c) 2026
 */

/*------------------------------------------------------------------------------
------    Includes
------------------------------------------------------------------------------*/
#include "drive_core.h"

#include <stddef.h>

/*------------------------------------------------------------------------------
------    Defines and Types
------------------------------------------------------------------------------*/
#define DRIVE_CORE_CURRENT_GAIN     0.01f    ///< ADC 1당 0.01 A
#define DRIVE_CORE_CURRENT_OFFSET   2048.0f  ///< 영전류 ADC(중점)
#define DRIVE_CORE_CURRENT_OCP_AMP  50.0f    ///< 과전류 한계 [A]
#define DRIVE_CORE_ENC_SINGLE_BITS  17U      ///< 17-bit → PPR=131072
#define DRIVE_CORE_ENC_OSP_RADSEC   1000.0f  ///< 과속 한계 [rad/s] (넉넉)
#define DRIVE_CORE_VDC_GAIN         0.01f    ///< ADC 1당 0.01 V
#define DRIVE_CORE_VDC_OVP_VOLT     400.0f   ///< 과전압 [V]
#define DRIVE_CORE_VDC_UVP_VOLT     10.0f    ///< 저전압 [V]
#define DRIVE_CORE_TEMP_OTP_CELSIUS 120.0f   ///< 과온 [°C]
#define DRIVE_CORE_TEMP_UTP_CELSIUS (-20.0f) ///< 저온 [°C]

/*------------------------------------------------------------------------------
------    Private Functions
------------------------------------------------------------------------------*/
static void initCurrentPolicy(CurrentInterface_t* pIntf) {
    pIntf->lpfAlpha             = 1.0f;   // 필터 없음(순시 전류)
    pIntf->limitMaxCurrent      = DRIVE_CORE_CURRENT_OCP_AMP;
    pIntf->gainAmpsPerAdc       = DRIVE_CORE_CURRENT_GAIN;
    pIntf->offsetAdc            = DRIVE_CORE_CURRENT_OFFSET;
    pIntf->limitOcpDelayTicks   = 3;
    pIntf->isOcpLatch           = false;
    pIntf->actualCurrent        = 0.0f;
    pIntf->isCalibrated         = true;   // 시뮬: 사전 교정 가정(영점=offsetAdc)
    pIntf->isCalibrating        = false;
    pIntf->state                = CURRENT_RESULT_OK;
    pIntf->cntOcpTicks          = 0;
    pIntf->calibrationSampleCount = 0;
    pIntf->calibrationSampleIndex = 0;
    pIntf->calibrationSum       = 0;
    // 하드웨어 함수포인터/인스턴스는 바인딩(시뮬 브리지)이 설정
    pIntf->pInstance            = NULL;
    pIntf->pConversionContext   = NULL;
    pIntf->convertRawToAmps     = NULL;
    pIntf->readRaw              = NULL;
}

/*------------------------------------------------------------------------------
------    Global Functions
------------------------------------------------------------------------------*/
void DriveCore_Init(DriveCore_t* pCore, float gainKp, float gainKi,
                    float samplingTimeSec, unsigned polePairs) {
    if (pCore == NULL) {
        return;
    }

    pCore->mode             = DRIVE_MODE_CURRENT;  // 부팅 직후 무회전(가장 안전)
    pCore->polePairs        = polePairs;
    pCore->samplingTimeSec  = samplingTimeSec;
    pCore->targetIdAmp      = 0.0f;
    pCore->targetIqAmp      = 0.0f;
    pCore->targetPositionRad    = 0.0f;
    pCore->targetVelocityRadSec = 0.0f;
    pCore->protectionTripped    = false;
    // 센서 스냅샷 0 초기화
    for (unsigned i = 0; i < DRIVE_CORE_PHASE_COUNT; ++i) {
        pCore->snapPhaseCurrentAmp[i] = 0.0f;
    }
    pCore->snapMechAngleRad  = 0.0f;
    pCore->snapMechVelRadSec = 0.0f;
    pCore->snapDcLinkVolt    = 0.0f;
    // 캐스케이드 PI는 미구성 상태(0). DriveCore_InitSpeed/PositionLoop 으로 설정.
    PID_Init(&pCore->pidSpeed,    0.0f, 0.0f, 0.0f, samplingTimeSec, 0.0f);
    PID_Init(&pCore->pidPosition, 0.0f, 0.0f, 0.0f, samplingTimeSec, 0.0f);

    // 전류 ×3 정책
    for (unsigned i = 0; i < DRIVE_CORE_PHASE_COUNT; ++i) {
        initCurrentPolicy(&pCore->phaseCurrent[i]);
    }

    // 엔코더 정책 (싱글턴 17-bit, 필터 없음, 넉넉한 OSP)
    Encoder_Reset(&pCore->encoder);
    Encoder_ConfigureType(&pCore->encoder, ENCODER_TYPE_SINGLETURN);
    Encoder_ConfigureResolution(&pCore->encoder, (uint8_t)DRIVE_CORE_ENC_SINGLE_BITS, 0);
    Encoder_ConfigureFilter(&pCore->encoder, 1.0f);
    Encoder_ConfigureLimits(&pCore->encoder, DRIVE_CORE_ENC_OSP_RADSEC);

    // VDC 정책
    pCore->vdc.gain            = DRIVE_CORE_VDC_GAIN;
    pCore->vdc.offset          = 0.0f;
    pCore->vdc.lpfAlpha        = 1.0f;
    pCore->vdc.limitMaxVoltage = DRIVE_CORE_VDC_OVP_VOLT;
    pCore->vdc.limitMinVoltage = DRIVE_CORE_VDC_UVP_VOLT;
    pCore->vdc.actualVoltage   = 0.0f;
    pCore->vdc.state           = VDC_RESULT_OK;
    pCore->vdc.pInstance       = NULL;
    pCore->vdc.readRaw         = NULL;

    // 온도 정책
    pCore->temp.lpfAlpha           = 1.0f;
    pCore->temp.limitMaxTemp       = DRIVE_CORE_TEMP_OTP_CELSIUS;
    pCore->temp.limitMinTemp       = DRIVE_CORE_TEMP_UTP_CELSIUS;
    pCore->temp.actualTemperature  = 25.0f;
    pCore->temp.state              = TEMP_RESULT_OK;
    pCore->temp.pInstance          = NULL;
    pCore->temp.pConversionContext = NULL;
    pCore->temp.convertRawToTemp   = NULL;
    pCore->temp.readRaw            = NULL;

    // 게이트드라이버 정책 (함수포인터는 바인딩이 설정)
    pCore->gateDriver.isFaultActiveLow  = false;
    pCore->gateDriver.isEnableActiveLow = false;
    pCore->gateDriver.isGateEnabled     = false;
    pCore->gateDriver.state             = GATEDRIVER_RESULT_OK;
    pCore->gateDriver.pInstance         = NULL;
    pCore->gateDriver.readFault         = NULL;
    pCore->gateDriver.writeGateEnable   = NULL;
    pCore->gateDriver.writeFaultReset   = NULL;
    pCore->gateDriver.writeDuty         = NULL;

    // FOC 전류 제어기
    CurrentController_Init(&pCore->controller, gainKp, gainKi, samplingTimeSec);
}

void DriveCore_SetTargetCurrent(DriveCore_t* pCore, float targetIdAmp, float targetIqAmp) {
    if (pCore == NULL) {
        return;
    }
    pCore->targetIdAmp = targetIdAmp;
    pCore->targetIqAmp = targetIqAmp;
}

void DriveCore_InitSpeedLoop(DriveCore_t* pCore, float gainKp, float gainKi,
                             float limitIqAmp, float loopTsSec) {
    if (pCore == NULL) {
        return;
    }
    PID_Init(&pCore->pidSpeed, gainKp, gainKi, 0.0f, loopTsSec, limitIqAmp);
}

void DriveCore_InitPositionLoop(DriveCore_t* pCore, float gainKp, float gainKi,
                                float limitVelRadSec, float loopTsSec) {
    if (pCore == NULL) {
        return;
    }
    PID_Init(&pCore->pidPosition, gainKp, gainKi, 0.0f, loopTsSec, limitVelRadSec);
}

void DriveCore_SetTargetVelocity(DriveCore_t* pCore, float targetVelocityRadSec) {
    if (pCore == NULL) {
        return;
    }
    pCore->targetVelocityRadSec = targetVelocityRadSec;
}

void DriveCore_SetTargetPosition(DriveCore_t* pCore, float targetPositionRad) {
    if (pCore == NULL) {
        return;
    }
    pCore->targetPositionRad = targetPositionRad;
}

void DriveCore_SetMode(DriveCore_t* pCore, DriveMode_t newMode) {
    if (pCore == NULL) {
        return;
    }

    // 새 모드에서 활성화되는 외측 루프마다 적분기 리셋 + 목표를 현재 측정값으로 씨딩(오차 0).
    const bool engagesSpeed    = (newMode == DRIVE_MODE_VELOCITY || newMode == DRIVE_MODE_POSITION);
    const bool engagesPosition = (newMode == DRIVE_MODE_POSITION);

    if (engagesPosition) {
        PID_Reset(&pCore->pidPosition);
        pCore->targetPositionRad = pCore->snapMechAngleRad;   // 현재 위치 유지(무충격)
    }
    if (engagesSpeed) {
        PID_Reset(&pCore->pidSpeed);
        pCore->targetVelocityRadSec = pCore->snapMechVelRadSec;  // 현재 속도(정지면 0)
    }
    if (newMode == DRIVE_MODE_CURRENT) {
        pCore->targetIqAmp = 0.0f;   // 이후 DriveCore_SetTargetCurrent 로 지령
    }

    // ★ mode 쓰기는 맨 마지막 — ISR이 "이전 ⊕ 새 모드" 둘 중 하나만 보도록(원자성).
    pCore->mode = newMode;
}

void DriveCore_ReadSensors(DriveCore_t* pCore) {
    if (pCore == NULL) {
        return;
    }

    // 전류 ×3 (전류 DAL 경유) → 스냅샷
    for (unsigned i = 0; i < DRIVE_CORE_PHASE_COUNT; ++i) {
        (void)Current_Update(&pCore->phaseCurrent[i]);
        pCore->snapPhaseCurrentAmp[i] = Current_GetCurrent(&pCore->phaseCurrent[i]);
    }

    // 회전자각/속도 (엔코더 DAL 경유) → 스냅샷
    const EncoderResult_t encRes = Encoder_Update(&pCore->encoder, pCore->samplingTimeSec);
    encoder_get_data(&pCore->encoder, &pCore->snapMechAngleRad, &pCore->snapMechVelRadSec);

    // DC 링크 전압 (VDC DAL 경유) → 스냅샷
    const VdcResult_t vdcRes = Vdc_Update(&pCore->vdc);
    pCore->snapDcLinkVolt = Vdc_GetVoltage(&pCore->vdc);

    // 온도 (온도 DAL 경유) + 보호 판정
    const TempResult_t tempRes = Temp_Update(&pCore->temp);
    pCore->protectionTripped =
        (vdcRes  != VDC_RESULT_OK) ||
        (tempRes != TEMP_RESULT_OK) ||
        (encRes  == ENCODER_RESULT_OVERSPEED);
    if (pCore->protectionTripped) {
        (void)GateDriver_Disable(&pCore->gateDriver);
    }
}

void DriveCore_SpeedLoopHook(DriveCore_t* pCore) {
    if (pCore == NULL) {
        return;
    }
    // 스냅샷 ω 사용 (이 박동에 읽은 값) → i_q 지령
    pCore->targetIqAmp = PID_Step(&pCore->pidSpeed, pCore->targetVelocityRadSec,
                                  pCore->snapMechVelRadSec);
}

void DriveCore_PositionLoopHook(DriveCore_t* pCore) {
    if (pCore == NULL) {
        return;
    }
    // 스냅샷 θ 사용 → 속도 지령(내측 속도 루프가 소비)
    pCore->targetVelocityRadSec = PID_Step(&pCore->pidPosition, pCore->targetPositionRad,
                                           pCore->snapMechAngleRad);
}

void DriveCore_CurrentControl(DriveCore_t* pCore) {
    if (pCore == NULL) {
        return;
    }

    // 게이트 OFF(DS402가 비-Operation 또는 보호트립): 중립 듀티(0.5=0전압, 코스트) 출력 +
    // 전류/외측 PI 적분기 리셋(비구동 중 windup 방지 → 재-enable 시 무충격).
    if (!pCore->gateDriver.isGateEnabled) {
        PID_Reset(&pCore->controller.pidId);
        PID_Reset(&pCore->controller.pidIq);
        PID_Reset(&pCore->pidSpeed);
        PID_Reset(&pCore->pidPosition);
        const PwmDuty_t neutral = { 0.5f, 0.5f, 0.5f };
        if (pCore->gateDriver.writeDuty != NULL) {
            (void)pCore->gateDriver.writeDuty(&pCore->gateDriver, neutral);
        }
        return;
    }

    // 스냅샷(이 박동에 읽은 센서값)으로 FOC 전류 제어
    CurrentControllerInput in;
    in.targetIdAmp       = pCore->targetIdAmp;
    in.targetIqAmp       = pCore->targetIqAmp;
    in.actualCurrentUamp = pCore->snapPhaseCurrentAmp[0];
    in.actualCurrentVamp = pCore->snapPhaseCurrentAmp[1];
    in.actualCurrentWamp = pCore->snapPhaseCurrentAmp[2];
    in.rotorAngleRad     = (float)pCore->polePairs * pCore->snapMechAngleRad;  // θ_e = P·θ_m
    in.dcLinkVoltageVdc  = pCore->snapDcLinkVolt;

    const SVPWM_t pwm = CurrentController_Update(&pCore->controller, &in);

    // 게이트드라이버 듀티 출력 (게이트드라이버 DAL 경유)
    const PwmDuty_t duty = { pwm.duty_u, pwm.duty_v, pwm.duty_w };
    if (pCore->gateDriver.writeDuty != NULL) {
        (void)pCore->gateDriver.writeDuty(&pCore->gateDriver, duty);
    }
}
/**< end of file */
