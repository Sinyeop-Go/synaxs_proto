/**
 * @file mock_current.h
 * @author sinyeop-go (tigergo98@gmail.com)
 * @brief Mock Current DAL Implementation for Testing
 * @version 0.1
 * @date 2026-05-19
 *
 * @copyright Copyright (c) 2026
 *
 */
#ifndef MOCK_CURRENT_H_
#define MOCK_CURRENT_H_

#ifdef __cplusplus
extern "C" {
#endif

/*------------------------------------------------------------------------------
------
------    Includes
------
------------------------------------------------------------------------------*/
#include "DAL/current/current.h"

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
#define MOCK_CURRENT_CHANNELS 3U   // U, V, W 3상 (각 채널 독립 raw 주입)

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
 * @brief Register the Mock Current implementation to the interface.
 * 
 * @param pCurrentInterface Pointer to CurrentInterface_t to be initialized.
 */
void register_current_mock(CurrentInterface_t* pCurrentInterface);

/**
 * @brief Unregister the Mock Current implementation.
 * 
 * @param pCurrentInterface Pointer to CurrentInterface_t to be cleared.
 */
void unregister_current_mock(CurrentInterface_t* pCurrentInterface);

/**
 * @brief Set custom raw ADC value for a specific phase channel.
 *
 * 채널은 CurrentInterface_t.pInstance 에 실린 인덱스로 식별된다(NULL → 채널 0).
 *
 * @param channel  채널 인덱스 (0=U, 1=V, 2=W). 범위 밖이면 무시.
 * @param rawValue 16-bit raw ADC value
 */
void Mock_Current_SetRawAdc(uint8_t channel, uint16_t rawValue);

/**
 * @brief Set hardware error to be returned by readRaw.
 * 
 * @param errorState CurrentResult_t state (CURRENT_RESULT_OK means no error)
 */
void Mock_Current_SetHwError(CurrentResult_t errorState);

/**
 * @brief Default mock linear conversion: (float)(rawValue - offset) * gain
 */
float Mock_Current_LinearConvert(uint16_t rawValue, float offset, float gain, void* pContext);

#ifdef __cplusplus
}
#endif

#endif /* MOCK_CURRENT_H_ */
/**< end of file */
