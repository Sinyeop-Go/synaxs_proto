/**
 * @file vdc.c
 * @author sinyeop-go (tigergo98@gmail.com)
 * @brief VDC (Voltage DC) Module Driver Abstraction Layer Implementation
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
#include "vdc.h"
#include <stddef.h>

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
void (*fp_register_vdc)(VdcInterface_t* pVdcInterface) = NULL;
void (*fp_unregister_vdc)(VdcInterface_t* pVdcInterface) = NULL;

/*------------------------------------------------------------------------------
------
------    Global Functions
------
------------------------------------------------------------------------------*/
VdcResult_t Vdc_Update(VdcInterface_t* pVdcInterface)
{
    if (pVdcInterface == NULL) {
        return VDC_RESULT_INVALID_PARAM;
    }

    if (pVdcInterface->readRaw == NULL) {
        pVdcInterface->state = VDC_RESULT_HW_ERR;
        return pVdcInterface->state;
    }

    uint16_t rawAdc = 0;
    VdcResult_t hwResult = pVdcInterface->readRaw(pVdcInterface, &rawAdc);
    
    if (hwResult != VDC_RESULT_OK) {
        pVdcInterface->state = hwResult;
        return pVdcInterface->state;
    }

    // 1. 스케일링
    float calcVol = ((float)rawAdc * pVdcInterface->gain) + pVdcInterface->offset;

    // 2. LPF 적용
    pVdcInterface->actualVoltage += (calcVol - pVdcInterface->actualVoltage) * pVdcInterface->lpfAlpha;

    // 3. 보호 로직(OVP, UVP) 체크
    if (pVdcInterface->actualVoltage >= pVdcInterface->limitMaxVoltage) {
        pVdcInterface->state = VDC_RESULT_OVP;
    } else if (pVdcInterface->actualVoltage < pVdcInterface->limitMinVoltage) {
        pVdcInterface->state = VDC_RESULT_UVP;
    } else {
        pVdcInterface->state = VDC_RESULT_OK;
    }

    return pVdcInterface->state;
}

float Vdc_GetVoltage(const VdcInterface_t* pVdcInterface)
{
    if (pVdcInterface == NULL) {
        return 0.0f;
    }
    return pVdcInterface->actualVoltage;
}

VdcResult_t Vdc_GetState(const VdcInterface_t* pVdcInterface)
{
    if (pVdcInterface == NULL) {
        return VDC_RESULT_INVALID_PARAM;
    }
    return pVdcInterface->state;
}
