/**
 * @file mock_current.c
 * @author sinyeop-go (tigergo98@gmail.com)
 * @brief Mock Current DAL Implementation for Testing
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
#include "mock_current.h"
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
static CurrentResult_t g_mockHwError = CURRENT_RESULT_OK;

/*------------------------------------------------------------------------------
------
------    Private Functions
------
------------------------------------------------------------------------------*/
static CurrentResult_t mock_readRaw(CurrentInterface_t* pIntf, uint16_t* pRawValue) {
    if (pIntf == NULL || pRawValue == NULL) {
        return CURRENT_RESULT_INVALID_PARAM;
    }

    if (g_mockHwError != CURRENT_RESULT_OK) {
        return g_mockHwError;
    }

    *pRawValue = g_mockRawAdc;
    return CURRENT_RESULT_OK;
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
void register_current_mock(CurrentInterface_t* pCurrentInterface) {
    if (pCurrentInterface != NULL) {
        pCurrentInterface->readRaw = mock_readRaw;
        // 초기화
        g_mockRawAdc = 0;
        g_mockHwError = CURRENT_RESULT_OK;
    }
}

void unregister_current_mock(CurrentInterface_t* pCurrentInterface) {
    if (pCurrentInterface != NULL) {
        pCurrentInterface->readRaw = NULL;
    }
}

void Mock_Current_SetRawAdc(uint16_t rawValue) {
    g_mockRawAdc = rawValue;
}

void Mock_Current_SetHwError(CurrentResult_t errorState) {
    g_mockHwError = errorState;
}

float Mock_Current_LinearConvert(uint16_t rawValue, float offset, float gain, void* pContext) {
    (void)pContext;
    return ((float)rawValue - offset) * gain;
}
