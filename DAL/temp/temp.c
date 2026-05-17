/**
 * @file temp.c
 * @author sinyeop-go (tigergo98@gmail.com)
 * @brief Temperature DAL (Device Abstraction Layer) Implementation
 * @version 0.1
 * @date 2026-05-17
 *
 * @copyright Copyright (c) 2026
 *
 */

/*------------------------------------------------------------------------------
------
------    Includes
------
------------------------------------------------------------------------------*/
#include "DAL/temp/temp.h"
#include <stddef.h>

/*------------------------------------------------------------------------------
------
------    Defines and Types
------
------------------------------------------------------------------------------*/

/*------------------------------------------------------------------------------
------
------    Private variables
------
------------------------------------------------------------------------------*/

/*------------------------------------------------------------------------------
------
------    Private Functions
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
void (*fp_register_temp)(TempInterface_t* pTempInterface) = NULL;
void (*fp_unregister_temp)(TempInterface_t* pTempInterface) = NULL;

/*------------------------------------------------------------------------------
------
------    Global Functions
------
------------------------------------------------------------------------------*/

TempResult_t Temp_Update(TempInterface_t* pTempInterface) {
    if (pTempInterface == NULL || pTempInterface->convertRawToTemp == NULL) {
        return TEMP_RESULT_INVALID_PARAM;
    }

    if (pTempInterface->readRaw == NULL) {
        pTempInterface->state = TEMP_RESULT_INVALID_PARAM;
        return TEMP_RESULT_INVALID_PARAM;
    }

    uint16_t rawValue = 0;
    TempResult_t readRes = pTempInterface->readRaw(pTempInterface, &rawValue);
    if (readRes != TEMP_RESULT_OK) {
        pTempInterface->state = readRes;
        return readRes;
    }

    // 1. Convert Raw ADC to Temperature
    float measuredTemp = pTempInterface->convertRawToTemp(rawValue, pTempInterface->pConversionContext);

    // 2. Apply Low Pass Filter (LPF)
    // lpfAlpha가 1.0이면 필터 없이 100% 반영
    pTempInterface->actualTemperature += pTempInterface->lpfAlpha * (measuredTemp - pTempInterface->actualTemperature);

    // 3. Safety Protection Logic
    if (pTempInterface->actualTemperature >= pTempInterface->limitMaxTemp) {
        pTempInterface->state = TEMP_RESULT_OTP;
    } else if (pTempInterface->actualTemperature <= pTempInterface->limitMinTemp) {
        pTempInterface->state = TEMP_RESULT_UTP;
    } else {
        pTempInterface->state = TEMP_RESULT_OK;
    }

    return pTempInterface->state;
}

float Temp_GetTemperature(const TempInterface_t* pTempInterface) {
    if (pTempInterface == NULL) {
        return 0.0f;
    }
    return pTempInterface->actualTemperature;
}

TempResult_t Temp_GetState(const TempInterface_t* pTempInterface) {
    if (pTempInterface == NULL) {
        return TEMP_RESULT_INVALID_PARAM;
    }
    return pTempInterface->state;
}
