/**
 * @file mock_gatedriver.c
 * @author sinyeop-go (tigergo98@gmail.com)
 * @brief Mock GateDriver DAL Source
 * @version 0.1
 * @date 2026-05-19
 *
 * @copyright Copyright (c) 2026
 *
 */
#include "mocks/mock_gatedriver.h"
#include <stddef.h>

/*------------------------------------------------------------------------------
------
------    Includes
------
------------------------------------------------------------------------------*/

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
static bool mockPhysFault = false;
static GateDriverResult_t mockHwError = GATEDRIVER_RESULT_OK;
static uint32_t mockResetCount = 0;
static bool mockPhysEnable = false;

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
static GateDriverResult_t Mock_GateDriver_ReadFault(GateDriverInterface_t* pInterface, bool* pFaultState) {
    if (pInterface == NULL || pFaultState == NULL) {
        return GATEDRIVER_RESULT_INVALID_PARAM;
    }
    if (mockHwError != GATEDRIVER_RESULT_OK) {
        return mockHwError;
    }
    // Active Low / High 에 따른 논리 핀 매핑 처리
    // mockPhysFault는 물리적 오류가 '발생했는지' 여부를 나타냄 (true: Fault, false: Normal)
    // readFault는 물리 핀의 전압 레벨을 읽는 것이므로:
    if (pInterface->isFaultActiveLow) {
        // Active Low 일 때는 오류 발생 시 핀 상태가 false(0), 평상시 true(1)
        *pFaultState = !mockPhysFault;
    } else {
        // Active High 일 때는 오류 발생 시 핀 상태가 true(1), 평상시 false(0)
        *pFaultState = mockPhysFault;
    }
    return GATEDRIVER_RESULT_OK;
}

static GateDriverResult_t Mock_GateDriver_WriteGateEnable(GateDriverInterface_t* pInterface, bool enableState) {
    if (pInterface == NULL) {
        return GATEDRIVER_RESULT_INVALID_PARAM;
    }
    if (mockHwError != GATEDRIVER_RESULT_OK) {
        return mockHwError;
    }
    // 물리 핀 활성화 레벨 매핑
    if (pInterface->isEnableActiveLow) {
        mockPhysEnable = !enableState;
    } else {
        mockPhysEnable = enableState;
    }
    return GATEDRIVER_RESULT_OK;
}

static GateDriverResult_t Mock_GateDriver_WriteFaultReset(GateDriverInterface_t* pInterface) {
    if (pInterface == NULL) {
        return GATEDRIVER_RESULT_INVALID_PARAM;
    }
    if (mockHwError != GATEDRIVER_RESULT_OK) {
        return mockHwError;
    }
    mockResetCount++;
    return GATEDRIVER_RESULT_OK;
}

void register_gatedriver_mock(GateDriverInterface_t* pInterface) {
    if (pInterface == NULL) return;
    pInterface->readFault = Mock_GateDriver_ReadFault;
    pInterface->writeGateEnable = Mock_GateDriver_WriteGateEnable;
    pInterface->writeFaultReset = Mock_GateDriver_WriteFaultReset;
}

void unregister_gatedriver_mock(GateDriverInterface_t* pInterface) {
    if (pInterface == NULL) return;
    pInterface->readFault = NULL;
    pInterface->writeGateEnable = NULL;
    pInterface->writeFaultReset = NULL;
}

void Mock_GateDriver_SetPhysicalFault(bool isPhysFaultActive) {
    mockPhysFault = isPhysFaultActive;
}

void Mock_GateDriver_SetHwError(GateDriverResult_t errorState) {
    mockHwError = errorState;
}

uint32_t Mock_GateDriver_GetResetCount(void) {
    return mockResetCount;
}

bool Mock_GateDriver_GetPhysicalEnableState(void) {
    // 물리 핀 상태가 아니라, 상위 레벨의 '논리 활성화 요구' 상태를 Mock이 정확히 반영하고 있는지
    // (Active Low/High 물리 매핑을 풀어서 물리 핀 상태로부터 원래의 논리 요구값을 역산)
    // mockPhysEnable 이 참이고 EnableActiveLow 가 참이면 논리적으로는 Enable(false) 상태
    // (여기서는 논리 enable 상태를 단순 추적하도록 함)
    return mockPhysEnable;
}
