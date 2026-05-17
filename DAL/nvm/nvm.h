/**
 * @file nvm.h
 * @author Sinyeop-Go (tigergo98@gmail.com)
 * @brief
 * @version 0.1
 * @date 2026-05-07
 *
 * @copyright Copyright (c) 2026
 *
 */
#ifndef NVM_H
#define NVM_H
/*------------------------------------------------------------------------------
------
------    Includes
------
------------------------------------------------------------------------------*/
#include <stdint.h>
#include <stdbool.h>

/*------------------------------------------------------------------------------
------
------    Defines and Types
------
------------------------------------------------------------------------------*/
/**
 * @brief NVM Result Enum
 */
typedef enum {
    NVM_RESULT_OK = 0,
    NVM_REGISTER_FAIL,
    NVM_RESULT_HW_ERR,
    NVM_RESULT_CRC_ERR,
    NVM_RESULT_TIMEOUT,
    NVM_RESULT_INVALID_PARAM,
    NVM_RESULT_ALIGNMENT_ERR,
    NVM_RESULT_BUSY
} NVM_Result_t;

/**
 * @brief NVM Hardware Interface Structure
 */
typedef struct NVM_Interface{
    uint32_t total_size;
    uint32_t page_size;
    uint32_t sector_size;
    void* instance;
    // 함수 포인터로 하드웨어 종속성 분리
    NVM_Result_t (*read)(struct NVM_Interface* nvm_interface, uint32_t address, uint8_t* buffer, uint32_t size);
    NVM_Result_t (*write)(struct NVM_Interface* nvm_interface, uint32_t address, const uint8_t* data, uint32_t size);
    NVM_Result_t (*erase)(struct NVM_Interface* nvm_interface, uint32_t address, uint32_t size);
    NVM_Result_t (*is_busy)(struct NVM_Interface* nvm_interface);
} NVM_Interface_t;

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
extern void (*fp_register_nvm)(NVM_Interface_t* nvm_interface);
extern void (*fp_unregister_nvm)(NVM_Interface_t* nvm_interface);
/*------------------------------------------------------------------------------
------
------    Global Functions
------
------------------------------------------------------------------------------*/

/**
 * @brief Common Write function with CRC appending
 * address can be a raw address or a mapped address for Param ID/Block
 */
NVM_Result_t NVM_Write(NVM_Interface_t* nvm_interface, uint32_t address, void* data, uint32_t size);

/**
 * @brief Common Read function with CRC verification
 */
NVM_Result_t NVM_Read(NVM_Interface_t* nvm_interface, uint32_t address, void* buffer, uint32_t size);

/**
 * @brief Common Erase function
 */
NVM_Result_t NVM_Erase(NVM_Interface_t* nvm_interface, uint32_t address, uint32_t size);

/**
 * @brief Check if NVM is busy
 */
bool NVM_IsBusy(NVM_Interface_t* nvm_interface);
#endif // NVM_H
/**< end of file */
