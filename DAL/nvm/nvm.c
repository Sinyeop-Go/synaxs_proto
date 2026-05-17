/**
 * @file nvm.c
 * @author Sinyeop-Go (tigergo98@gmail.com)
 * @brief
 * @version 0.1
 * @date 2026-05-08
 *
 * @copyright Copyright (c) 2026
 *
 */

/*------------------------------------------------------------------------------
------
------    Includes
------
------------------------------------------------------------------------------*/
#include "nvm.h"

/*------------------------------------------------------------------------------
------
------    Defines and Types
------
------------------------------------------------------------------------------*/
#define NVM_NULL (void*)(0)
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
void (*fp_register_nvm)(NVM_Interface_t* nvm_interface) = NVM_NULL;
void (*fp_unregister_nvm)(NVM_Interface_t* nvm_interface) = NVM_NULL;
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

NVM_Result_t NVM_Write(NVM_Interface_t* nvm_interface, uint32_t address, void* data, uint32_t size)
{
    if(NVM_NULL == nvm_interface->write)
    {
        return NVM_REGISTER_FAIL;
    }
    return nvm_interface->write(nvm_interface, address, data, size);
}


NVM_Result_t NVM_Read(NVM_Interface_t* nvm_interface, uint32_t address, void* buffer, uint32_t size)
{
    if(NVM_NULL == nvm_interface->read)
    {
        return NVM_REGISTER_FAIL;
    }
    return nvm_interface->read(nvm_interface, address, buffer, size);
}

NVM_Result_t NVM_Erase(NVM_Interface_t* nvm_interface, uint32_t address, uint32_t size)
{
    if(NVM_NULL == nvm_interface->erase)
    {
        return NVM_REGISTER_FAIL;
    }
    return nvm_interface->erase(nvm_interface, address, size);
}


bool NVM_IsBusy(NVM_Interface_t* nvm_interface)
{
    if(NVM_NULL == nvm_interface->is_busy)
    {
        return true;
    }
    return nvm_interface->is_busy(nvm_interface);
}