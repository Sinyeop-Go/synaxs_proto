/**
 * @file current.c
 * @author sinyeop-go (tigergo98@gmail.com)
 * @brief Current DAL (Device Abstraction Layer) Implementation
 * @version 0.1
 * @date 2026-05-19
 *
 * @copyright Copyright (c) 2026
 *
 */

/*------------------------------------------------------------------------------
------
------    Includes
------
------------------------------------------------------------------------------*/
#include "DAL/current/current.h"
#include <stddef.h>
#include <math.h>

/*------------------------------------------------------------------------------
------
------    Defines and Types
------
------------------------------------------------------------------------------*/

/*------------------------------------------------------------------------------
------
------    Private Functions
------
------------------------------------------------------------------------------*/

/*------------------------------------------------------------------------------
------
------    Private variables
------
------------------------------------------------------------------------------*/

/*------------------------------------------------------------------------------
------
------    Macro
------
------------------------------------------------------------------------------*/

/*------------------------------------------------------------------------------
------
------    Global variables(external)
------
------------------------------------------------------------------------------*/
void (*fp_register_current)(CurrentInterface_t* pCurrentInterface) = NULL;
void (*fp_unregister_current)(CurrentInterface_t* pCurrentInterface) = NULL;

/*------------------------------------------------------------------------------
------
------    Global Functions
------
------------------------------------------------------------------------------*/

CurrentResult_t Current_Update(CurrentInterface_t* pIntf) {
    if (pIntf == NULL) {
        return CURRENT_RESULT_INVALID_PARAM;
    }

    // 필수 함수 포인터 검증
    if (pIntf->readRaw == NULL) {
        pIntf->state = CURRENT_RESULT_INVALID_PARAM;
        return CURRENT_RESULT_INVALID_PARAM;
    }

    // 1) 교정 미수행 시 안전 잠금 및 업데이트 차단
    if (!pIntf->isCalibrated) {
        if (pIntf->isCalibrating) {
            pIntf->state = CURRENT_RESULT_CALIBRATING;
            return CURRENT_RESULT_CALIBRATING;
        }
        pIntf->state = CURRENT_RESULT_NOT_CALIBRATED;
        return CURRENT_RESULT_NOT_CALIBRATED;
    }

    // 2) 이미 OCP 래치 에러 상태이고 래치 옵션 활성화 시 안전 잠금 상태 유지
    if (pIntf->state == CURRENT_RESULT_OCP && pIntf->isOcpLatch) {
        uint16_t rawValue = 0;
        // 상태는 OCP이나 필터링 값은 계속 갱신
        CurrentResult_t readRes = pIntf->readRaw(pIntf, &rawValue);
        if (readRes == CURRENT_RESULT_OK) {
            float measuredCurrent = 0.0f;
            if (pIntf->convertRawToAmps != NULL) {
                measuredCurrent = pIntf->convertRawToAmps(rawValue, pIntf->offsetAdc, pIntf->gainAmpsPerAdc, pIntf->pConversionContext);
            } else {
                measuredCurrent = ((float)rawValue - pIntf->offsetAdc) * pIntf->gainAmpsPerAdc;
            }

            if (pIntf->lpfAlpha > 0.0f && pIntf->lpfAlpha <= 1.0f) {
                pIntf->actualCurrent += pIntf->lpfAlpha * (measuredCurrent - pIntf->actualCurrent);
            } else {
                pIntf->actualCurrent = measuredCurrent;
            }
        }
        return CURRENT_RESULT_OCP;
    }

    // 3) ADC 데이터 취득
    uint16_t rawValue = 0;
    CurrentResult_t readRes = pIntf->readRaw(pIntf, &rawValue);
    if (readRes != CURRENT_RESULT_OK) {
        pIntf->state = readRes;
        return readRes;
    }

    // 4) 물리 전류 스케일링 변환
    float measuredCurrent = 0.0f;
    if (pIntf->convertRawToAmps != NULL) {
        measuredCurrent = pIntf->convertRawToAmps(rawValue, pIntf->offsetAdc, pIntf->gainAmpsPerAdc, pIntf->pConversionContext);
    } else {
        measuredCurrent = ((float)rawValue - pIntf->offsetAdc) * pIntf->gainAmpsPerAdc;
    }

    // 5) LPF 필터링 적용
    if (pIntf->lpfAlpha > 0.0f && pIntf->lpfAlpha <= 1.0f) {
        pIntf->actualCurrent += pIntf->lpfAlpha * (measuredCurrent - pIntf->actualCurrent);
    } else {
        pIntf->actualCurrent = measuredCurrent;
    }

    // 6) 과전류 보호(OCP) 판정 (절댓값 기준 Glitch Filter 적용)
    if (fabsf(pIntf->actualCurrent) >= pIntf->limitMaxCurrent) {
        pIntf->cntOcpTicks++;
        if (pIntf->cntOcpTicks >= pIntf->limitOcpDelayTicks) {
            pIntf->state = CURRENT_RESULT_OCP;
        }
    } else {
        pIntf->cntOcpTicks = 0;
        if (pIntf->state == CURRENT_RESULT_OCP) {
            // OCP 래치 옵션 미활성화 시 안전 범위 복귀에 따라 자동 해제
            if (!pIntf->isOcpLatch) {
                pIntf->state = CURRENT_RESULT_OK;
            }
        } else {
            pIntf->state = CURRENT_RESULT_OK;
        }
    }

    return pIntf->state;
}

CurrentResult_t Current_StartCalibration(CurrentInterface_t* pIntf, uint32_t sampleCount) {
    if (pIntf == NULL) {
        return CURRENT_RESULT_INVALID_PARAM;
    }

    pIntf->isCalibrated = false;
    pIntf->isCalibrating = true;
    pIntf->calibrationSampleIndex = 0;
    pIntf->calibrationSum = 0;

    if (sampleCount == 0) {
        pIntf->calibrationSampleCount = CURRENT_CALIBRATION_SAMPLES_DEFAULT;
    } else {
        pIntf->calibrationSampleCount = sampleCount;
    }

    pIntf->state = CURRENT_RESULT_CALIBRATING;
    return CURRENT_RESULT_CALIBRATING;
}

CurrentResult_t Current_UpdateCalibration(CurrentInterface_t* pIntf) {
    if (pIntf == NULL) {
        return CURRENT_RESULT_INVALID_PARAM;
    }

    if (pIntf->readRaw == NULL) {
        pIntf->state = CURRENT_RESULT_INVALID_PARAM;
        return CURRENT_RESULT_INVALID_PARAM;
    }

    if (!pIntf->isCalibrating) {
        return CURRENT_RESULT_INVALID_PARAM;
    }

    uint16_t rawValue = 0;
    CurrentResult_t readRes = pIntf->readRaw(pIntf, &rawValue);
    if (readRes != CURRENT_RESULT_OK) {
        pIntf->isCalibrating = false;
        pIntf->isCalibrated = false;
        pIntf->state = readRes;
        return readRes;
    }

    pIntf->calibrationSum += rawValue;
    pIntf->calibrationSampleIndex++;

    if (pIntf->calibrationSampleIndex >= pIntf->calibrationSampleCount) {
        pIntf->offsetAdc = (float)pIntf->calibrationSum / (float)pIntf->calibrationSampleCount;
        pIntf->isCalibrated = true;
        pIntf->isCalibrating = false;
        pIntf->state = CURRENT_RESULT_OK;
        return CURRENT_RESULT_OK;
    }

    return CURRENT_RESULT_CALIBRATING;
}

float Current_GetCurrent(const CurrentInterface_t* pIntf) {
    if (pIntf == NULL) {
        return 0.0f;
    }
    return pIntf->actualCurrent;
}

CurrentResult_t Current_GetState(const CurrentInterface_t* pIntf) {
    if (pIntf == NULL) {
        return CURRENT_RESULT_INVALID_PARAM;
    }
    return pIntf->state;
}

CurrentResult_t Current_ResetState(CurrentInterface_t* pIntf) {
    if (pIntf == NULL) {
        return CURRENT_RESULT_INVALID_PARAM;
    }

    pIntf->cntOcpTicks = 0;
    if (pIntf->isCalibrated) {
        pIntf->state = CURRENT_RESULT_OK;
    } else {
        pIntf->state = CURRENT_RESULT_NOT_CALIBRATED;
    }

    return pIntf->state;
}
