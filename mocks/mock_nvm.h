/**
 * @file mock_nvm.h
 * @author sinyeop-go (tigergo98@gmail.com)
 * @brief 
 * @version 0.1
 * @date 2026-05-17
 *
 * @copyright Copyright (c) 2026
 *
 */
#ifndef MOCK_NVM_H_
#define MOCK_NVM_H_

/*------------------------------------------------------------------------------
------
------    Includes
------
------------------------------------------------------------------------------*/
#include "DAL/nvm/nvm.h"

#ifdef __cplusplus
extern "C" {
#endif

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
 * @brief Register the Mock NVM implementation to the given NVM interface.
 * 
 * @param nvm_interface Pointer to NVM_Interface_t to be initialized.
 */
void register_nvm_mock(NVM_Interface_t* nvm_interface);

/**
 * @brief Unregister the Mock NVM implementation.
 * 
 * @param nvm_interface Pointer to NVM_Interface_t to be cleared.
 */
void unregister_nvm_mock(NVM_Interface_t* nvm_interface);

/**
 * @brief Set a custom file path for the mock NVM.
 * 
 * @param filepath Path to the file.
 */
void Mock_NVM_SetFilePath(const char* filepath);

/**
 * @brief Close the file handle and physically remove the file to reset the state.
 */
void Mock_NVM_Reset(void);

#ifdef __cplusplus
}
#endif

#endif /* MOCK_NVM_H_ */
/**< end of file */
