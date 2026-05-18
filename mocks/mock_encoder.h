/**
 * @file mock_encoder.h
 * @author sinyeop-go (tigergo98@gmail.com)
 * @brief Mock Encoder Hardware Implementation
 * @version 0.1
 * @date 2026-05-18
 *
 * @copyright Copyright (c) 2026
 *
 */
#ifndef MOCK_ENCODER_H_
#define MOCK_ENCODER_H_

#ifdef __cplusplus
extern "C" {
#endif

/*------------------------------------------------------------------------------
------
------    Includes
------
------------------------------------------------------------------------------*/
#include "DAL/encoder/encoder.h"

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
 * @brief Register the Mock Encoder implementation.
 *
 * @param pEncoderInterface Pointer to encoder_t to be initialized.
 */
void register_encoder_mock(encoder_t* pEncoderInterface);

/**
 * @brief Unregister the Mock Encoder implementation.
 *
 * @param pEncoderInterface Pointer to encoder_t to be cleared.
 */
void unregister_encoder_mock(encoder_t* pEncoderInterface);

/**
 * @brief Set custom raw encoder data to be returned by mock.
 *
 * @param rawPulse Single-turn pulse or cumulative pulse
 * @param multiTurnCount Multi-turn count for combined mode
 */
void Mock_Encoder_SetRawData(int32_t rawPulse, int32_t multiTurnCount);

/**
 * @brief Set custom raw hardware error to mock.
 *
 * @param errorState EncoderResult_t state (OK for normal operation)
 */
void Mock_Encoder_SetHwError(EncoderResult_t errorState);

#ifdef __cplusplus
}
#endif

#endif /* MOCK_ENCODER_H_ */
/**< end of file */
