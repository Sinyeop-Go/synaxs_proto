/**
 * @file mock_gatedriver.h
 * @author sinyeop-go (tigergo98@gmail.com)
 * @brief Mock GateDriver DAL Implementation
 * @version 0.1
 * @date 2026-05-19
 *
 * @copyright Copyright (c) 2026
 *
 */
#ifndef MOCK_GATEDRIVER_H_
#define MOCK_GATEDRIVER_H_

#ifdef __cplusplus
extern "C" {
#endif

/*------------------------------------------------------------------------------
------
------    Includes
------
------------------------------------------------------------------------------*/
#include "DAL/gatedriver/gatedriver.h"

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
 * @brief Register the Mock GateDriver implementation to the given interface.
 * 
 * @param pInterface Pointer to GateDriverInterface_t to be initialized.
 */
void register_gatedriver_mock(GateDriverInterface_t* pInterface);

/**
 * @brief Unregister the Mock GateDriver implementation.
 * 
 * @param pInterface Pointer to GateDriverInterface_t to be cleared.
 */
void unregister_gatedriver_mock(GateDriverInterface_t* pInterface);

/**
 * @brief Set whether the physical Fault pin is active/asserted.
 * 
 * @param isPhysFaultActive Physical fault pin state (true: Fault active, false: Normal)
 */
void Mock_GateDriver_SetPhysicalFault(bool isPhysFaultActive);

/**
 * @brief Set an explicit hardware error state to be returned by readFault/writeGateEnable.
 * 
 * @param errorState GateDriverResult_t state (GATEDRIVER_RESULT_OK means no error)
 */
void Mock_GateDriver_SetHwError(GateDriverResult_t errorState);

/**
 * @brief Get the count of physical reset pulse executions (writeFaultReset calls).
 * 
 * @return uint32_t Reset execution count
 */
uint32_t Mock_GateDriver_GetResetCount(void);

/**
 * @brief Get the last state written to physical Gate Enable.
 *
 * @return bool Last physical enable state (true: Enabled, false: Disabled)
 */
bool Mock_GateDriver_GetPhysicalEnableState(void);

/**
 * @brief Get the last 3-phase PWM duty written via writeDuty.
 *
 * 시뮬레이션에서는 이 캡처값이 모터 플랜트로 전달되는 듀티 명령에 해당한다.
 *
 * @return PwmDuty_t Last written normalized duty (0.0 ~ 1.0)
 */
PwmDuty_t Mock_GateDriver_GetLastDuty(void);

#ifdef __cplusplus
}
#endif

#endif /* MOCK_GATEDRIVER_H_ */
/**< end of file */
