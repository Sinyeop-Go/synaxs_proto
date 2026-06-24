/**
 * @file    drive_ds402.h
 * @author  sinyeop-go (tigergo98@gmail.com)
 * @brief   DS402(CiA 402) 드라이브 상태머신 — 전원/구동 상태 + Controlword/Statusword
 * @version 0.1
 * @date    2026-06-24
 * @copyright Copyright (c) 2026
 *
 * 하드웨어/DriveCore 비의존 순수 C. 상위(마스터)가 Controlword(0x6040)로 명령하고
 * 드라이브가 Statusword(0x6041)로 보고하는 표준 8-상태 머신. 보호트립·정지 같은 이벤트는
 * Ds402Inputs_t 로 추상 주입한다(하드웨어 모름). 게이트 enable 권한(PowerStageEnabled)과
 * Quick Stop·Fault 천이를 결정하며, 실제 배선(게이트/모드)은 DriveApp 글루가 담당한다.
 * malloc 금지·정적 상태. 설계: docs/Design/ds402-fsm.md.
 */
#ifndef APP_DRIVE_DS402_H_
#define APP_DRIVE_DS402_H_

#ifdef __cplusplus
extern "C" {
#endif

/*------------------------------------------------------------------------------
------    Includes
------------------------------------------------------------------------------*/
#include <stdbool.h>
#include <stdint.h>

/*------------------------------------------------------------------------------
------    Defines and Types
------------------------------------------------------------------------------*/
/** @brief CiA 402 드라이브 상태(8종). */
typedef enum {
    DS402_STATE_NOT_READY_TO_SWITCH_ON = 0,  ///< 전원 인가 직후 자기진단
    DS402_STATE_SWITCH_ON_DISABLED,          ///< 구동 금지(안전 대기)
    DS402_STATE_READY_TO_SWITCH_ON,          ///< 스위치온 준비
    DS402_STATE_SWITCHED_ON,                 ///< 스위치온(여자, 토크 아직)
    DS402_STATE_OPERATION_ENABLED,           ///< 구동 허용(게이트 ON)
    DS402_STATE_QUICK_STOP_ACTIVE,           ///< 급정지 중
    DS402_STATE_FAULT_REACTION_ACTIVE,       ///< 고장 반응 중
    DS402_STATE_FAULT,                       ///< 고장 정지(리셋 대기)
} Ds402State_t;

/** @brief Quick Stop 옵션(0x605A 대응, 확장 여지). */
typedef enum {
    DS402_QUICKSTOP_DISABLE_DRIVE     = 0,  ///< 즉시 게이트 차단(coast)
    DS402_QUICKSTOP_RAMP_THEN_DISABLE = 2,  ///< 감속 후 Switch On Disabled(기본)
} Ds402QuickStopOption_t;

/** @brief FSM 갱신에 주입하는 추상 이벤트(하드웨어 비의존). */
typedef struct {
    bool faultPresent;       ///< 보호 트립(OVP/UVP/OTP/OCP/OSP) 활성
    bool quickStopComplete;  ///< 급정지 감속 완료(정지) 여부
} Ds402Inputs_t;

/** @brief DS402 상태머신 컨텍스트(객체사전 일부 포함). */
typedef struct {
    Ds402State_t           state;                   ///< 현재 상태
    uint16_t               controlword;             ///< 0x6040 (마스터 명령)
    bool                   prevFaultResetBit;       ///< bit7 상승에지 검출용
    Ds402QuickStopOption_t quickStopOption;         ///< Quick Stop 정책
    int8_t                 modeOfOperation;         ///< 0x6060 (요청 모드)
    int8_t                 modeOfOperationDisplay;  ///< 0x6061 (실제 적용 모드)
} Ds402_t;

/*------------------------------------------------------------------------------
------    Global Functions
------------------------------------------------------------------------------*/
/** @brief 초기화. state=Not Ready, controlword=0, quickStopOption=RAMP_THEN_DISABLE. */
void Ds402_Init(Ds402_t* pFsm);

/** @brief Controlword(0x6040) 설정. 다음 Ds402_Update 에서 디코드/적용. */
void Ds402_SetControlword(Ds402_t* pFsm, uint16_t controlword);

/**
 * @brief 한 백그라운드 사이클: 보호/정지 이벤트 + Controlword → 상태 천이.
 * @note  보호트립은 모든 상태에서 Fault Reaction 우선. Not Ready 는 자동으로
 *        Switch On Disabled 로 진입한다. NULL 인자는 무시(방어).
 */
void Ds402_Update(Ds402_t* pFsm, const Ds402Inputs_t* pInputs);

/** @brief 현재 상태의 Statusword(0x6041) 인코딩. */
uint16_t Ds402_Statusword(const Ds402_t* pFsm);

/** @brief 게이트 출력 허용 여부(Operation Enabled, 또는 RAMP Quick Stop 감속 중). */
bool Ds402_PowerStageEnabled(const Ds402_t* pFsm);

/** @brief Quick Stop Active 상태 여부(상위가 속도0 감속 지령 인가용). */
bool Ds402_QuickStopActive(const Ds402_t* pFsm);

#ifdef __cplusplus
}
#endif

#endif /* APP_DRIVE_DS402_H_ */
/**< end of file */
