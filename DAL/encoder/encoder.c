/**
 * @file encoder.c
 * @author sinyeop-go (tigergo98@gmail.com)
 * @brief Encoder Interface Device Abstraction Layer Source Code
 * @version 0.1
 * @date 2026-05-18
 *
 * @copyright Copyright (c) 2026
 *
 */
#include "encoder.h"
#include <stddef.h>

/*------------------------------------------------------------------------------
------
------    Private Variables
------
------------------------------------------------------------------------------*/
#define PI_VAL 3.141592653589793f

/*------------------------------------------------------------------------------
------
------    Global Variables
------
------------------------------------------------------------------------------*/
void (*fp_register_encoder)(encoder_t* pEncoderInterface) = NULL;
void (*fp_unregister_encoder)(encoder_t* pEncoderInterface) = NULL;

/*------------------------------------------------------------------------------
------
------    Global Functions
------
------------------------------------------------------------------------------*/

EncoderResult_t Encoder_Reset(encoder_t* pEncoderInterface)
{
    if (pEncoderInterface == NULL) {
        return ENCODER_RESULT_INVALID_PARAM;
    }

    pEncoderInterface->type = ENCODER_TYPE_SINGLETURN;
    pEncoderInterface->singleTurnBits = 0;
    pEncoderInterface->multiTurnBits = 0;
    pEncoderInterface->pulsePerRev = 0;
    pEncoderInterface->lpfAlpha = 0.0f;
    pEncoderInterface->limitMaxSpeedRadSec = 0.0f;

    pEncoderInterface->actualPositionPulse = 0;
    pEncoderInterface->actualMultiTurnCount = 0;
    pEncoderInterface->actualPositionRad = 0.0f;
    pEncoderInterface->actualVelocityRadSec = 0.0f;
    pEncoderInterface->isHomingComplete = false;
    pEncoderInterface->state = ENCODER_RESULT_OK;

    pEncoderInterface->prevPositionPulse = 0;
    pEncoderInterface->isFirstUpdate = true;

    pEncoderInterface->pInstance = NULL;
    pEncoderInterface->init = NULL;
    pEncoderInterface->readRaw = NULL;
    pEncoderInterface->deinit = NULL;

    // 만약 Mock 또는 실드라이버 등록용 함수 포인터가 설정되어 있다면 드라이버 바인딩
    if (fp_register_encoder != NULL) {
        fp_register_encoder(pEncoderInterface);
    }

    return ENCODER_RESULT_OK;
}

EncoderResult_t Encoder_ConfigureType(encoder_t* pEncoderInterface, EncoderType_t type)
{
    if (pEncoderInterface == NULL) {
        return ENCODER_RESULT_INVALID_PARAM;
    }
    pEncoderInterface->type = type;
    return ENCODER_RESULT_OK;
}

EncoderResult_t Encoder_ConfigureResolution(encoder_t* pEncoderInterface, uint8_t singleTurnBits, uint8_t multiTurnBits)
{
    if (pEncoderInterface == NULL) {
        return ENCODER_RESULT_INVALID_PARAM;
    }
    if (singleTurnBits == 0 || singleTurnBits >= 32) {
        return ENCODER_RESULT_INVALID_PARAM;
    }
    pEncoderInterface->singleTurnBits = singleTurnBits;
    pEncoderInterface->multiTurnBits = multiTurnBits;
    pEncoderInterface->pulsePerRev = 1U << singleTurnBits;
    return ENCODER_RESULT_OK;
}

EncoderResult_t Encoder_ConfigureFilter(encoder_t* pEncoderInterface, float alpha)
{
    if (pEncoderInterface == NULL) {
        return ENCODER_RESULT_INVALID_PARAM;
    }
    if (alpha < 0.0f || alpha > 1.0f) {
        return ENCODER_RESULT_INVALID_PARAM;
    }
    pEncoderInterface->lpfAlpha = alpha;
    return ENCODER_RESULT_OK;
}

EncoderResult_t Encoder_ConfigureLimits(encoder_t* pEncoderInterface, float limitMaxSpeedRadSec)
{
    if (pEncoderInterface == NULL) {
        return ENCODER_RESULT_INVALID_PARAM;
    }
    if (limitMaxSpeedRadSec <= 0.0f) {
        return ENCODER_RESULT_INVALID_PARAM;
    }
    pEncoderInterface->limitMaxSpeedRadSec = limitMaxSpeedRadSec;
    return ENCODER_RESULT_OK;
}

EncoderResult_t Encoder_Update(encoder_t* pEncoderInterface, float ts)
{
    if (pEncoderInterface == NULL) {
        return ENCODER_RESULT_INVALID_PARAM;
    }

    if (ts <= 0.0f) {
        pEncoderInterface->state = ENCODER_RESULT_INVALID_PARAM;
        return ENCODER_RESULT_INVALID_PARAM;
    }

    if (pEncoderInterface->readRaw == NULL) {
        pEncoderInterface->state = ENCODER_RESULT_HW_ERR;
        return ENCODER_RESULT_HW_ERR;
    }

    EncoderRawData_t rawData = {0};
    EncoderResult_t readRes = pEncoderInterface->readRaw(pEncoderInterface, &rawData);
    if (readRes != ENCODER_RESULT_OK) {
        pEncoderInterface->state = readRes;
        return readRes;
    }

    int32_t diffPulse = 0;

    // 최초 업데이트인 경우 보정용 이전 펄스를 현재 수신 데이터로 초기화
    if (pEncoderInterface->isFirstUpdate) {
        if (pEncoderInterface->type == ENCODER_TYPE_COMBINED) {
            pEncoderInterface->actualMultiTurnCount = rawData.multiTurnCount;
            pEncoderInterface->actualPositionPulse = (rawData.multiTurnCount * (int32_t)pEncoderInterface->pulsePerRev) + rawData.rawPulse;
        } else {
            pEncoderInterface->actualPositionPulse = rawData.rawPulse;
            if (pEncoderInterface->pulsePerRev > 0) {
                pEncoderInterface->actualMultiTurnCount = rawData.rawPulse / (int32_t)pEncoderInterface->pulsePerRev;
            }
        }
        pEncoderInterface->prevPositionPulse = pEncoderInterface->actualPositionPulse;
        pEncoderInterface->isFirstUpdate = false;
    }

    switch (pEncoderInterface->type) {
        case ENCODER_TYPE_SINGLETURN: {
            diffPulse = rawData.rawPulse - pEncoderInterface->prevPositionPulse;
            int32_t pprHalf = (int32_t)(pEncoderInterface->pulsePerRev / 2);

            // 싱글턴 랩어라운드(Wrap-around) 보정
            if (diffPulse > pprHalf) {
                diffPulse -= (int32_t)pEncoderInterface->pulsePerRev;
            } else if (diffPulse < -pprHalf) {
                diffPulse += (int32_t)pEncoderInterface->pulsePerRev;
            }

            pEncoderInterface->actualPositionPulse += diffPulse;
            if (pEncoderInterface->pulsePerRev > 0) {
                pEncoderInterface->actualMultiTurnCount = pEncoderInterface->actualPositionPulse / (int32_t)pEncoderInterface->pulsePerRev;
            }
            pEncoderInterface->prevPositionPulse = rawData.rawPulse; // 싱글턴은 로우 펄스로 갱신
            break;
        }
        case ENCODER_TYPE_MULTITURN: {
            pEncoderInterface->actualPositionPulse = rawData.rawPulse;
            if (pEncoderInterface->pulsePerRev > 0) {
                pEncoderInterface->actualMultiTurnCount = pEncoderInterface->actualPositionPulse / (int32_t)pEncoderInterface->pulsePerRev;
            }
            diffPulse = pEncoderInterface->actualPositionPulse - pEncoderInterface->prevPositionPulse;
            pEncoderInterface->prevPositionPulse = pEncoderInterface->actualPositionPulse;
            break;
        }
        case ENCODER_TYPE_COMBINED: {
            pEncoderInterface->actualMultiTurnCount = rawData.multiTurnCount;
            pEncoderInterface->actualPositionPulse = (rawData.multiTurnCount * (int32_t)pEncoderInterface->pulsePerRev) + rawData.rawPulse;
            diffPulse = pEncoderInterface->actualPositionPulse - pEncoderInterface->prevPositionPulse;
            pEncoderInterface->prevPositionPulse = pEncoderInterface->actualPositionPulse;
            break;
        }
        default:
            pEncoderInterface->state = ENCODER_RESULT_INVALID_PARAM;
            return ENCODER_RESULT_INVALID_PARAM;
    }

    // 라디안 위치 연산: actualPositionRad = actualPositionPulse * (2 * PI / PPR)
    if (pEncoderInterface->pulsePerRev > 0) {
        pEncoderInterface->actualPositionRad = (float)pEncoderInterface->actualPositionPulse * (2.0f * PI_VAL / (float)pEncoderInterface->pulsePerRev);
    } else {
        pEncoderInterface->actualPositionRad = 0.0f;
    }

    // 각속도 계산 (LPF 필터링): calcVel = diffPulse * (2 * PI / PPR) / ts
    float calcVel = 0.0f;
    if (pEncoderInterface->pulsePerRev > 0) {
        calcVel = ((float)diffPulse * (2.0f * PI_VAL / (float)pEncoderInterface->pulsePerRev)) / ts;
    }
    pEncoderInterface->actualVelocityRadSec += (calcVel - pEncoderInterface->actualVelocityRadSec) * pEncoderInterface->lpfAlpha;

    // 과속도 감지 (OSP - Over Speed Protection)
    float absVel = pEncoderInterface->actualVelocityRadSec;
    if (absVel < 0.0f) {
        absVel = -absVel;
    }

    if (absVel >= pEncoderInterface->limitMaxSpeedRadSec) {
        pEncoderInterface->state = ENCODER_RESULT_OVERSPEED;
        return ENCODER_RESULT_OVERSPEED;
    }

    pEncoderInterface->state = ENCODER_RESULT_OK;
    return ENCODER_RESULT_OK;
}

void encoder_get_data(encoder_t* pEncoderInterface, float* pPosRad, float* pVelRadSec)
{
    if (pEncoderInterface == NULL) {
        if (pPosRad != NULL) {
            *pPosRad = 0.0f;
        }
        if (pVelRadSec != NULL) {
            *pVelRadSec = 0.0f;
        }
        return;
    }

    if (pPosRad != NULL) {
        *pPosRad = pEncoderInterface->actualPositionRad;
    }

    if (pVelRadSec != NULL) {
        *pVelRadSec = pEncoderInterface->actualVelocityRadSec;
    }
}

EncoderResult_t Encoder_GetState(const encoder_t* pEncoderInterface)
{
    if (pEncoderInterface == NULL) {
        return ENCODER_RESULT_INVALID_PARAM;
    }
    return pEncoderInterface->state;
}

void Encoder_SetHoming(encoder_t* pEncoderInterface, float homingPositionRad)
{
    if (pEncoderInterface == NULL) {
        return;
    }

    float pulsePerRad = (float)pEncoderInterface->pulsePerRev / (2.0f * PI_VAL);
    int32_t homingPulse = (int32_t)(homingPositionRad * pulsePerRad);

    pEncoderInterface->actualPositionPulse = homingPulse;
    if (pEncoderInterface->pulsePerRev > 0) {
        pEncoderInterface->actualMultiTurnCount = homingPulse / (int32_t)pEncoderInterface->pulsePerRev;
    } else {
        pEncoderInterface->actualMultiTurnCount = 0;
    }
    pEncoderInterface->actualPositionRad = homingPositionRad;

    // 싱글턴 타입인 경우, prevPositionPulse는 기존 로우 펄스 값을 유지해야 다음 Update에서 증분(delta)을 올바르게 계산할 수 있음.
    // 멀티턴/결합형의 경우, 다음 Update에서 rawData로부터 전체 위치를 새로 동기화하므로 prevPositionPulse를 homingPulse로 맞춤.
    if (pEncoderInterface->type != ENCODER_TYPE_SINGLETURN) {
        pEncoderInterface->prevPositionPulse = homingPulse;
    }
    pEncoderInterface->isHomingComplete = true;
}
