/**
 * @file    drive_ds402.c
 * @author  sinyeop-go (tigergo98@gmail.com)
 * @brief   DS402(CiA 402) 드라이브 상태머신 구현 (순수 C)
 * @version 0.1
 * @date    2026-06-24
 * @copyright Copyright (c) 2026
 */

/*------------------------------------------------------------------------------
------    Includes
------------------------------------------------------------------------------*/
#include "drive_ds402.h"

#include <stddef.h>

/*------------------------------------------------------------------------------
------    Defines and Types
------------------------------------------------------------------------------*/
/** @brief Controlword 디코드 결과(Fault Reset 은 에지로 별도 처리). */
typedef enum {
    DS402_CMD_NONE = 0,
    DS402_CMD_SHUTDOWN,          ///< &0x87==0x06
    DS402_CMD_SWITCH_ON,         ///< &0x8F==0x07 (Disable Operation 겸용)
    DS402_CMD_ENABLE_OPERATION,  ///< &0x8F==0x0F
    DS402_CMD_DISABLE_VOLTAGE,   ///< &0x82==0x00
    DS402_CMD_QUICK_STOP,        ///< &0x86==0x02
} Ds402Command_t;

/*------------------------------------------------------------------------------
------    Private Functions
------------------------------------------------------------------------------*/
/** @brief Controlword 비트마스크 → 명령. 우선순위: EnableOp > SwitchOn > Shutdown > QuickStop > DisableVoltage. */
static Ds402Command_t decodeCommand(uint16_t cw) {
    if ((cw & 0x8FU) == 0x0FU) {
        return DS402_CMD_ENABLE_OPERATION;
    }
    if ((cw & 0x8FU) == 0x07U) {
        return DS402_CMD_SWITCH_ON;
    }
    if ((cw & 0x87U) == 0x06U) {
        return DS402_CMD_SHUTDOWN;
    }
    if ((cw & 0x86U) == 0x02U) {
        return DS402_CMD_QUICK_STOP;
    }
    if ((cw & 0x82U) == 0x00U) {
        return DS402_CMD_DISABLE_VOLTAGE;
    }
    return DS402_CMD_NONE;
}

/*------------------------------------------------------------------------------
------    Global Functions
------------------------------------------------------------------------------*/
void Ds402_Init(Ds402_t* pFsm) {
    if (pFsm == NULL) {
        return;
    }
    pFsm->state                  = DS402_STATE_NOT_READY_TO_SWITCH_ON;
    pFsm->controlword            = 0U;
    pFsm->prevFaultResetBit      = false;
    pFsm->quickStopOption        = DS402_QUICKSTOP_RAMP_THEN_DISABLE;
    pFsm->modeOfOperation        = 0;
    pFsm->modeOfOperationDisplay = 0;
}

void Ds402_SetControlword(Ds402_t* pFsm, uint16_t controlword) {
    if (pFsm != NULL) {
        pFsm->controlword = controlword;
    }
}

void Ds402_Update(Ds402_t* pFsm, const Ds402Inputs_t* pInputs) {
    if (pFsm == NULL || pInputs == NULL) {
        return;
    }

    // Fault Reset: bit7 상승에지
    const bool faultResetBit  = ((pFsm->controlword & 0x80U) != 0U);
    const bool faultResetEdge = faultResetBit && !pFsm->prevFaultResetBit;
    pFsm->prevFaultResetBit   = faultResetBit;

    // ── 고장 처리(최우선) ──
    if (pFsm->state == DS402_STATE_FAULT_REACTION_ACTIVE) {
        pFsm->state = DS402_STATE_FAULT;   // 반응 완료(1 사이클) → Fault
        return;
    }
    if (pFsm->state == DS402_STATE_FAULT) {
        if (faultResetEdge && !pInputs->faultPresent) {
            pFsm->state = DS402_STATE_SWITCH_ON_DISABLED;  // transition 15
        }
        return;
    }
    if (pInputs->faultPresent) {
        pFsm->state = DS402_STATE_FAULT_REACTION_ACTIVE;   // transition 13 (any → reaction)
        return;
    }

    // ── 전원/구동 자동 천이 ──
    if (pFsm->state == DS402_STATE_NOT_READY_TO_SWITCH_ON) {
        pFsm->state = DS402_STATE_SWITCH_ON_DISABLED;      // transition 1 (자동)
        return;
    }

    const Ds402Command_t cmd = decodeCommand(pFsm->controlword);

    switch (pFsm->state) {
        case DS402_STATE_SWITCH_ON_DISABLED:
            if (cmd == DS402_CMD_SHUTDOWN) {
                pFsm->state = DS402_STATE_READY_TO_SWITCH_ON;   // 2
            }
            break;

        case DS402_STATE_READY_TO_SWITCH_ON:
            if (cmd == DS402_CMD_SWITCH_ON || cmd == DS402_CMD_ENABLE_OPERATION) {
                pFsm->state = DS402_STATE_SWITCHED_ON;          // 3
            } else if (cmd == DS402_CMD_DISABLE_VOLTAGE || cmd == DS402_CMD_QUICK_STOP) {
                pFsm->state = DS402_STATE_SWITCH_ON_DISABLED;   // 7
            }
            break;

        case DS402_STATE_SWITCHED_ON:
            if (cmd == DS402_CMD_ENABLE_OPERATION) {
                pFsm->state = DS402_STATE_OPERATION_ENABLED;    // 4
            } else if (cmd == DS402_CMD_SHUTDOWN) {
                pFsm->state = DS402_STATE_READY_TO_SWITCH_ON;   // 6
            } else if (cmd == DS402_CMD_DISABLE_VOLTAGE || cmd == DS402_CMD_QUICK_STOP) {
                pFsm->state = DS402_STATE_SWITCH_ON_DISABLED;   // 10
            }
            break;

        case DS402_STATE_OPERATION_ENABLED:
            if (cmd == DS402_CMD_SWITCH_ON) {                   // Disable Operation
                pFsm->state = DS402_STATE_SWITCHED_ON;          // 5
            } else if (cmd == DS402_CMD_SHUTDOWN) {
                pFsm->state = DS402_STATE_READY_TO_SWITCH_ON;   // 8
            } else if (cmd == DS402_CMD_DISABLE_VOLTAGE) {
                pFsm->state = DS402_STATE_SWITCH_ON_DISABLED;   // 9
            } else if (cmd == DS402_CMD_QUICK_STOP) {
                // 옵션에 따라: 즉시 차단(DISABLE_DRIVE) 또는 능동 감속(RAMP).
                pFsm->state = (pFsm->quickStopOption == DS402_QUICKSTOP_DISABLE_DRIVE)
                                  ? DS402_STATE_SWITCH_ON_DISABLED   // 11→12 즉시
                                  : DS402_STATE_QUICK_STOP_ACTIVE;   // 11
            }
            break;

        case DS402_STATE_QUICK_STOP_ACTIVE:
            if (cmd == DS402_CMD_ENABLE_OPERATION) {
                pFsm->state = DS402_STATE_OPERATION_ENABLED;    // 16 (복귀 허용)
            } else if (cmd == DS402_CMD_DISABLE_VOLTAGE) {
                pFsm->state = DS402_STATE_SWITCH_ON_DISABLED;
            } else if (pInputs->quickStopComplete) {
                pFsm->state = DS402_STATE_SWITCH_ON_DISABLED;   // 12 (감속 완료)
            }
            break;

        default:
            break;
    }
}

uint16_t Ds402_Statusword(const Ds402_t* pFsm) {
    if (pFsm == NULL) {
        return 0U;
    }
    switch (pFsm->state) {
        case DS402_STATE_NOT_READY_TO_SWITCH_ON: return 0x0000U;
        case DS402_STATE_SWITCH_ON_DISABLED:     return 0x0040U;
        case DS402_STATE_READY_TO_SWITCH_ON:     return 0x0031U;
        case DS402_STATE_SWITCHED_ON:            return 0x0033U;
        case DS402_STATE_OPERATION_ENABLED:      return 0x0037U;
        case DS402_STATE_QUICK_STOP_ACTIVE:      return 0x0017U;
        case DS402_STATE_FAULT_REACTION_ACTIVE:  return 0x001FU;
        case DS402_STATE_FAULT:                  return 0x0008U;
        default:                                 return 0x0000U;
    }
}

bool Ds402_PowerStageEnabled(const Ds402_t* pFsm) {
    if (pFsm == NULL) {
        return false;
    }
    if (pFsm->state == DS402_STATE_OPERATION_ENABLED) {
        return true;
    }
    // RAMP 옵션의 Quick Stop 은 능동 감속(제동 토크)이 필요 → 게이트 ON 유지.
    return (pFsm->state == DS402_STATE_QUICK_STOP_ACTIVE &&
            pFsm->quickStopOption == DS402_QUICKSTOP_RAMP_THEN_DISABLE);
}

bool Ds402_QuickStopActive(const Ds402_t* pFsm) {
    return (pFsm != NULL && pFsm->state == DS402_STATE_QUICK_STOP_ACTIVE);
}
/**< end of file */
