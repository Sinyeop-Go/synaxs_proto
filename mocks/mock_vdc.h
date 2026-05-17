/**
 * @file mock_vdc.h
 * @author sinyeop-go (tigergo98@gmail.com)
 * @brief Mock VDC Hardware Implementation
 * @version 0.1
 * @date 2026-05-17
 *
 * @copyright Copyright (c) 2026
 *
 */
#ifndef MOCK_VDC_H_
#define MOCK_VDC_H_

#ifdef __cplusplus
extern "C" {
#endif

/*------------------------------------------------------------------------------
------
------    Includes
------
------------------------------------------------------------------------------*/
#include "DAL/vdc/vdc.h"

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

/*------------------------------------------------------------------------------
------
------    Global Functions
------
------------------------------------------------------------------------------*/

/**
 * @brief Register the Mock VDC implementation to the given VDC interface.
 * 
 * @param pVdcInterface Pointer to VdcInterface_t to be initialized.
 */
void register_vdc_mock(VdcInterface_t* pVdcInterface);

/**
 * @brief Unregister the Mock VDC implementation.
 * 
 * @param pVdcInterface Pointer to VdcInterface_t to be cleared.
 */
void unregister_vdc_mock(VdcInterface_t* pVdcInterface);

/**
 * @brief Set a custom raw ADC value to be returned by the Mock VDC.
 * 
 * @param rawValue 16-bit raw ADC value
 */
void Mock_VDC_SetRawAdc(uint16_t rawValue);

/**
 * @brief Set an explicit hardware error state to be returned by readRaw.
 * 
 * @param errorState VdcResult_t state (VDC_RESULT_OK means no error)
 */
void Mock_VDC_SetHwError(VdcResult_t errorState);

#ifdef __cplusplus
}
#endif

#endif /* MOCK_VDC_H_ */
/**< end of file */
