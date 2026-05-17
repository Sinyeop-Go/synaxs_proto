/**
 * @file mock_temp.c
 * @author sinyeop-go (tigergo98@gmail.com)
 * @brief Mock Temperature DAL Implementation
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
#include "mock_temp.h"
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
static uint16_t g_mockRawAdc = 0;
static TempResult_t g_mockHwError = TEMP_RESULT_OK;

/*------------------------------------------------------------------------------
------
------    Private Functions
------
------------------------------------------------------------------------------*/
static TempResult_t mock_readRaw(TempInterface_t* pTempInterface, uint16_t* pRawValue) {
    if (pTempInterface == NULL || pRawValue == NULL) {
        return TEMP_RESULT_INVALID_PARAM;
    }

    if (g_mockHwError != TEMP_RESULT_OK) {
        return g_mockHwError;
    }

    *pRawValue = g_mockRawAdc;
    return TEMP_RESULT_OK;
}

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

/*------------------------------------------------------------------------------
------
------    Global Functions
------
------------------------------------------------------------------------------*/
void register_temp_mock(TempInterface_t* pTempInterface) {
    if (pTempInterface != NULL) {
        pTempInterface->readRaw = mock_readRaw;
        // 테스트 초기 상태 리셋
        g_mockRawAdc = 0;
        g_mockHwError = TEMP_RESULT_OK;
    }
}

void unregister_temp_mock(TempInterface_t* pTempInterface) {
    if (pTempInterface != NULL) {
        pTempInterface->readRaw = NULL;
    }
}

void Mock_Temp_SetRawAdc(uint16_t rawValue) {
    g_mockRawAdc = rawValue;
}

void Mock_Temp_SetHwError(TempResult_t errorState) {
    g_mockHwError = errorState;
}

float Mock_Temp_LinearConvert(uint16_t rawValue, void* pContext) {
    if (pContext != NULL) {
        float gain = *(float*)pContext;
        return (float)rawValue * gain;
    }
    return (float)rawValue; // 기본적으로 1:1 리턴
}
