/**
 * @file gatedriver.c
 * @author sinyeop-go (tigergo98@gmail.com)
 * @brief GateDriver Module Driver Abstraction Layer Source
 * @version 0.1
 * @date 2026-05-19
 *
 * @copyright Copyright (c) 2026
 *
 */
#include "DAL/gatedriver/gatedriver.h"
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
void (*fp_register_gatedriver)(GateDriverInterface_t* pGateDriverInterface) = NULL;
void (*fp_unregister_gatedriver)(GateDriverInterface_t* pGateDriverInterface) = NULL;

/*------------------------------------------------------------------------------
------
------    Global Functions
------
------------------------------------------------------------------------------*/
GateDriverResult_t GateDriver_Update(GateDriverInterface_t* pInterface) {
    if (pInterface == NULL) {
        return GATEDRIVER_RESULT_INVALID_PARAM;
    }

    // 필수 함수 포인터 검증 (부재 시 즉시 안전 차단 강제 및 에러 반환)
    if (pInterface->readFault == NULL || pInterface->writeGateEnable == NULL) {
        pInterface->isGateEnabled = false;
        if (pInterface->writeGateEnable != NULL) {
            pInterface->writeGateEnable(pInterface, false);
        }
        pInterface->state = GATEDRIVER_RESULT_INVALID_PARAM;
        return GATEDRIVER_RESULT_INVALID_PARAM;
    }

    // 1) 래치 검사: 이미 소프트웨어 오류 래치(FAULT) 상태인 경우 이중 잠금 강제 유지
    if (pInterface->state == GATEDRIVER_RESULT_FAULT) {
        pInterface->isGateEnabled = false;
        pInterface->writeGateEnable(pInterface, false);
        return GATEDRIVER_RESULT_FAULT;
    }

    // 2) 물리 Fault 입력 상태 읽기
    bool isPhysFaultPinAsserted = false;
    GateDriverResult_t hwResult = pInterface->readFault(pInterface, &isPhysFaultPinAsserted);
    if (hwResult != GATEDRIVER_RESULT_OK) {
        pInterface->state = hwResult;
        pInterface->isGateEnabled = false;
        pInterface->writeGateEnable(pInterface, false);
        return hwResult;
    }

    // Active Level에 따른 Fault 활성화 여부 계산
    bool isFaultActive = false;
    if (pInterface->isFaultActiveLow) {
        // Active Low: 핀 전압이 false(0) 일 때 Fault Active
        isFaultActive = !isPhysFaultPinAsserted;
    } else {
        // Active High: 핀 전압이 true(1) 일 때 Fault Active
        isFaultActive = isPhysFaultPinAsserted;
    }

    // 3) Fault 상태 시 이중 안전 차단 실행 및 래치
    if (isFaultActive) {
        pInterface->state = GATEDRIVER_RESULT_FAULT;
        pInterface->isGateEnabled = false;
        pInterface->writeGateEnable(pInterface, false);
        return GATEDRIVER_RESULT_FAULT;
    }

    return GATEDRIVER_RESULT_OK;
}

GateDriverResult_t GateDriver_Enable(GateDriverInterface_t* pInterface) {
    if (pInterface == NULL) {
        return GATEDRIVER_RESULT_INVALID_PARAM;
    }
    if (pInterface->writeGateEnable == NULL) {
        return GATEDRIVER_RESULT_INVALID_PARAM;
    }

    // Fault 래치 상태에서는 전력 스테이지 기동 거부
    if (pInterface->state == GATEDRIVER_RESULT_FAULT) {
        return GATEDRIVER_RESULT_FAULT;
    }

    // 물리적 Gate 활성화 핀 제어 수행
    GateDriverResult_t result = pInterface->writeGateEnable(pInterface, true);
    if (result == GATEDRIVER_RESULT_OK) {
        pInterface->isGateEnabled = true;
    }
    return result;
}

GateDriverResult_t GateDriver_Disable(GateDriverInterface_t* pInterface) {
    if (pInterface == NULL) {
        return GATEDRIVER_RESULT_INVALID_PARAM;
    }
    if (pInterface->writeGateEnable == NULL) {
        return GATEDRIVER_RESULT_INVALID_PARAM;
    }

    // 물리적 Gate 비활성화 핀 제어 수행
    GateDriverResult_t result = pInterface->writeGateEnable(pInterface, false);
    if (result == GATEDRIVER_RESULT_OK) {
        pInterface->isGateEnabled = false;
    }
    return result;
}

GateDriverResult_t GateDriver_ClearFault(GateDriverInterface_t* pInterface) {
    if (pInterface == NULL) {
        return GATEDRIVER_RESULT_INVALID_PARAM;
    }
    if (pInterface->readFault == NULL || pInterface->writeFaultReset == NULL) {
        return GATEDRIVER_RESULT_INVALID_PARAM;
    }

    // 1) 외부 원인이 해결되었는지(물리 Fault가 복구되었는지) 먼저 검사
    bool isPhysFaultPinAsserted = false;
    GateDriverResult_t hwResult = pInterface->readFault(pInterface, &isPhysFaultPinAsserted);
    if (hwResult != GATEDRIVER_RESULT_OK) {
        return hwResult;
    }

    bool isFaultActive = false;
    if (pInterface->isFaultActiveLow) {
        isFaultActive = !isPhysFaultPinAsserted;
    } else {
        isFaultActive = isPhysFaultPinAsserted;
    }

    // 물리 원인이 제거되지 않은 경우, 래치 해제 불가
    if (isFaultActive) {
        pInterface->state = GATEDRIVER_RESULT_FAULT;
        return GATEDRIVER_RESULT_FAULT;
    }

    // 2) 물리 리셋 핀 트리거를 통해 드라이버 HW 리셋 펄스 인가
    GateDriverResult_t resetResult = pInterface->writeFaultReset(pInterface);
    if (resetResult == GATEDRIVER_RESULT_OK) {
        pInterface->state = GATEDRIVER_RESULT_OK;
        // 복구 직후는 항상 안전을 위해 Gate Disable 상태를 수동 유지
        pInterface->isGateEnabled = false;
    }
    return resetResult;
}

GateDriverResult_t GateDriver_SetDuty(GateDriverInterface_t* pInterface, PwmDuty_t duty) {
    if (pInterface == NULL) {
        return GATEDRIVER_RESULT_INVALID_PARAM;
    }
    if (pInterface->writeDuty == NULL) {
        return GATEDRIVER_RESULT_INVALID_PARAM;
    }

    // 하드 안전: Fault 래치 상태에서는 명령 듀티를 무시하고 0 듀티를 강제 출력
    if (pInterface->state == GATEDRIVER_RESULT_FAULT) {
        PwmDuty_t zeroDuty = {0.0f, 0.0f, 0.0f};
        pInterface->writeDuty(pInterface, zeroDuty);
        return GATEDRIVER_RESULT_FAULT;
    }

    // 정상 상태: 명령 듀티를 출력단(바인딩 구현)으로 전달
    return pInterface->writeDuty(pInterface, duty);
}

GateDriverResult_t GateDriver_GetState(const GateDriverInterface_t* pInterface) {
    if (pInterface == NULL) {
        return GATEDRIVER_RESULT_INVALID_PARAM;
    }
    return pInterface->state;
}

