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
#include <stdint.h>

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
static uint16_t g_mockRawAdc[MOCK_CURRENT_CHANNELS] = {0};
static CurrentResult_t g_mockHwError = CURRENT_RESULT_OK;

// pInstance(채널 인덱스)를 안전하게 해석. NULL → 채널 0(단일채널 호환).
static uint8_t mock_channelOf(const CurrentInterface_t* pIntf) {
    uintptr_t ch = (uintptr_t)pIntf->pInstance;
    return (ch < MOCK_CURRENT_CHANNELS) ? (uint8_t)ch : 0U;
}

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

    *pRawValue = g_mockRawAdc[mock_channelOf(pIntf)];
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
        // 초기화 (전 채널)
        for (uint8_t ch = 0; ch < MOCK_CURRENT_CHANNELS; ++ch) {
            g_mockRawAdc[ch] = 0;
        }
        g_mockHwError = CURRENT_RESULT_OK;
    }
}

void unregister_current_mock(CurrentInterface_t* pCurrentInterface) {
    if (pCurrentInterface != NULL) {
        pCurrentInterface->readRaw = NULL;
    }
}

void Mock_Current_SetRawAdc(uint8_t channel, uint16_t rawValue) {
    if (channel < MOCK_CURRENT_CHANNELS) {
        g_mockRawAdc[channel] = rawValue;
    }
}

void Mock_Current_SetHwError(CurrentResult_t errorState) {
    g_mockHwError = errorState;
}

float Mock_Current_LinearConvert(uint16_t rawValue, float offset, float gain, void* pContext) {
    (void)pContext;
    return ((float)rawValue - offset) * gain;
}
