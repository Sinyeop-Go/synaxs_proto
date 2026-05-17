/**
 * @file mock_vdc.c
 * @author sinyeop-go (tigergo98@gmail.com)
 * @brief Mock VDC Hardware Implementation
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
#include "mock_vdc.h"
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
static uint16_t g_mockRawAdcValue = 0;
static VdcResult_t g_mockHwErrorState = VDC_RESULT_OK;

/*------------------------------------------------------------------------------
------
------    Private Functions
------
------------------------------------------------------------------------------*/
static VdcResult_t Mock_ReadRawAdc(struct VdcInterface* pVdcInterface, uint16_t* pRawValue)
{
    (void)pVdcInterface; // Not used in mock
    
    if (g_mockHwErrorState != VDC_RESULT_OK) {
        return g_mockHwErrorState;
    }

    if (pRawValue != NULL) {
        *pRawValue = g_mockRawAdcValue;
    }

    return VDC_RESULT_OK;
}

/*------------------------------------------------------------------------------
------
------    Global Functions
------
------------------------------------------------------------------------------*/

void register_vdc_mock(VdcInterface_t* pVdcInterface)
{
    if (pVdcInterface == NULL) {
        return;
    }

    // Initialize mock state
    g_mockRawAdcValue = 0;
    g_mockHwErrorState = VDC_RESULT_OK;

    // Connect mock hardware function
    pVdcInterface->readRaw = Mock_ReadRawAdc;
    pVdcInterface->pInstance = NULL; // Mock doesn't need an instance
}

void unregister_vdc_mock(VdcInterface_t* pVdcInterface)
{
    if (pVdcInterface != NULL) {
        pVdcInterface->readRaw = NULL;
        pVdcInterface->pInstance = NULL;
    }
}

void Mock_VDC_SetRawAdc(uint16_t rawValue)
{
    g_mockRawAdcValue = rawValue;
}

void Mock_VDC_SetHwError(VdcResult_t errorState)
{
    g_mockHwErrorState = errorState;
}
