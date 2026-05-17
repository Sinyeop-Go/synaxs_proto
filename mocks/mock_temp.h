/**
 * @file mock_temp.h
 * @author sinyeop-go (tigergo98@gmail.com)
 * @brief Mock Temperature DAL Implementation
 * @version 0.1
 * @date 2026-05-17
 *
 * @copyright Copyright (c) 2026
 *
 */
#ifndef MOCK_TEMP_H_
#define MOCK_TEMP_H_

#ifdef __cplusplus
extern "C" {
#endif

/*------------------------------------------------------------------------------
------
------    Includes
------
------------------------------------------------------------------------------*/
#include "DAL/temp/temp.h"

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
 * @brief Register the Mock Temp implementation to the given interface.
 * 
 * @param pTempInterface Pointer to TempInterface_t to be initialized.
 */
void register_temp_mock(TempInterface_t* pTempInterface);

/**
 * @brief Unregister the Mock Temp implementation.
 * 
 * @param pTempInterface Pointer to TempInterface_t to be cleared.
 */
void unregister_temp_mock(TempInterface_t* pTempInterface);

/**
 * @brief Set a custom raw ADC value to be returned by the Mock.
 * 
 * @param rawValue 16-bit raw ADC value
 */
void Mock_Temp_SetRawAdc(uint16_t rawValue);

/**
 * @brief Set an explicit hardware error state to be returned by readRaw.
 * 
 * @param errorState TempResult_t state (TEMP_RESULT_OK means no error)
 */
void Mock_Temp_SetHwError(TempResult_t errorState);

/**
 * @brief Default mock linear conversion function for testing.
 *        Assumes pContext is a float pointer representing a simple gain.
 *        If pContext is NULL, returns rawValue as is.
 */
float Mock_Temp_LinearConvert(uint16_t rawValue, void* pContext);

#ifdef __cplusplus
}
#endif

#endif /* MOCK_TEMP_H_ */
/**< end of file */
