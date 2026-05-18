/**
 * @file mock_encoder.c
 * @author sinyeop-go (tigergo98@gmail.com)
 * @brief Mock Encoder Hardware Implementation Source Code
 * @version 0.1
 * @date 2026-05-18
 *
 * @copyright Copyright (c) 2026
 *
 */

/*------------------------------------------------------------------------------
------
------    Includes
------
------------------------------------------------------------------------------*/
#include "mock_encoder.h"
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
static int32_t g_mockRawPulse = 0;
static int32_t g_mockMultiTurnCount = 0;
static EncoderResult_t g_mockHwErrorState = ENCODER_RESULT_OK;

/*------------------------------------------------------------------------------
------
------    Private Functions
------
------------------------------------------------------------------------------*/
static EncoderResult_t Mock_Init(struct EncoderInterface* pEncoderInterface)
{
    (void)pEncoderInterface;
    if (g_mockHwErrorState != ENCODER_RESULT_OK) {
        return g_mockHwErrorState;
    }
    return ENCODER_RESULT_OK;
}

static EncoderResult_t Mock_ReadRawEncoder(struct EncoderInterface* pEncoderInterface, EncoderRawData_t* pRawData)
{
    (void)pEncoderInterface; // Not used in mock

    if (g_mockHwErrorState != ENCODER_RESULT_OK) {
        return g_mockHwErrorState;
    }

    if (pRawData != NULL) {
        pRawData->rawPulse = g_mockRawPulse;
        pRawData->multiTurnCount = g_mockMultiTurnCount;
    }

    return ENCODER_RESULT_OK;
}

static EncoderResult_t Mock_Deinit(struct EncoderInterface* pEncoderInterface)
{
    (void)pEncoderInterface;
    return ENCODER_RESULT_OK;
}

/*------------------------------------------------------------------------------
------
------    Global Functions
------
------------------------------------------------------------------------------*/

void register_encoder_mock(encoder_t* pEncoderInterface)
{
    if (pEncoderInterface == NULL) {
        return;
    }

    // Initialize mock state
    g_mockRawPulse = 0;
    g_mockMultiTurnCount = 0;
    g_mockHwErrorState = ENCODER_RESULT_OK;

    // Connect mock hardware functions
    pEncoderInterface->init = Mock_Init;
    pEncoderInterface->readRaw = Mock_ReadRawEncoder;
    pEncoderInterface->deinit = Mock_Deinit;
    pEncoderInterface->pInstance = NULL; // Mock doesn't need an instance
}

void unregister_encoder_mock(encoder_t* pEncoderInterface)
{
    if (pEncoderInterface != NULL) {
        pEncoderInterface->init = NULL;
        pEncoderInterface->readRaw = NULL;
        pEncoderInterface->deinit = NULL;
        pEncoderInterface->pInstance = NULL;
    }
}

void Mock_Encoder_SetRawData(int32_t rawPulse, int32_t multiTurnCount)
{
    g_mockRawPulse = rawPulse;
    g_mockMultiTurnCount = multiTurnCount;
}

void Mock_Encoder_SetHwError(EncoderResult_t errorState)
{
    g_mockHwErrorState = errorState;
}
