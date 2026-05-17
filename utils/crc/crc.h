/**
 * @file crc.h
 * @author Sinyeop-Go (tigergo98@gmail.com)
 * @brief CRC 계산 라이브러리
 * @version 0.1
 * @date 2026-05-07
 *
 * @copyright Copyright (c) 2026
 *
 */
#ifndef CRC_H
#define CRC_H

/*------------------------------------------------------------------------------
------
------    Includes
------
------------------------------------------------------------------------------*/
#include <stdint.h>
#include <stddef.h>

/*------------------------------------------------------------------------------
------
------    Defines and Types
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
#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Calculate CRC-16 Modbus
 * Poly: 0x8005, Init: 0xFFFF, RefIn: True, RefOut: True, XorOut: 0x0000
 */
uint16_t crc16_modbus(const uint8_t *data, size_t length);

/**
 * @brief Calculate CRC-16 CCITT (CCITT-FALSE)
 * Poly: 0x1021, Init: 0xFFFF, RefIn: False, RefOut: False, XorOut: 0x0000
 */
uint16_t crc16_ccitt(const uint8_t *data, size_t length);

/**
 * @brief Calculate CRC-32 (Standard / Reflected)
 * Poly: 0x04C11DB7, Init: 0xFFFFFFFF, RefIn: True, RefOut: True, XorOut: 0xFFFFFFFF
 */
uint32_t crc32_modbus(const uint8_t *data, size_t length);

/**
 * @brief Calculate CRC-32 CCITT (Normal)
 * Poly: 0x04C11DB7, Init: 0xFFFFFFFF, RefIn: False, RefOut: False, XorOut: 0xFFFFFFFF
 */
uint32_t crc32_ccitt(const uint8_t *data, size_t length);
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

#ifdef __cplusplus
}
#endif

#endif // CRC_H

/**< end of file */