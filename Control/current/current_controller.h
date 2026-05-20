/**
 * @file current_controller.h
 * @author Sinyeop-Go (tigergo98@gmail.com)
 * @brief Current Controller for FOC motor control
 * @version 0.1
 * @date 2026-05-19
 *
 * @copyright Copyright (c) 2026
 *
 */
#ifndef CURRENT_CONTROLLER_H_
#define CURRENT_CONTROLLER_H_

/*------------------------------------------------------------------------------
------
------    Includes
------
------------------------------------------------------------------------------*/
#include "pid/pid.h"
#include "foc/foc.h"

/*------------------------------------------------------------------------------
------
------    Defines and Types
------
------------------------------------------------------------------------------*/
typedef struct {
    float targetIdAmp;                   // 목표 d축 전류 [Amp]
    float targetIqAmp;                   // 목표 q축 전류 [Amp]
    float actualCurrentUamp;             // 실제 U상 전류 피드백 [Amp]
    float actualCurrentVamp;             // 실제 V상 전류 피드백 [Amp]
    float actualCurrentWamp;             // 실제 W상 전류 피드백 [Amp]
    float rotorAngleRad;                 // 입력된 로터 전기각 [Rad]
    float dcLinkVoltageVdc;              // 입력된 DC 링크 전압 [Vdc]
} CurrentControllerInput;

typedef struct {
    /* 1. 제어기 상태 블록 (PI Controllers) */
    PID_Controller_t pidId;              // d축 전류 제어용 PI 인스턴스
    PID_Controller_t pidIq;              // q축 전류 제어용 PI 인스턴스

    /* 2. 제어 주기 및 물리 제한 파라미터 (Control Parameters) */
    float samplingTimeSec;               // 제어 주기 [Sec]
    float limitMaxOutputVoltageVolt;     // 최대 출력 한계 전압 [Volt]
    
    /* 3. 입력 상태 모니터링 변수 (States) */
    CurrentControllerInput input;        // 최근 입력 상태 모니터링
} CurrentController;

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
 * @brief 전류 제어기 인스턴스를 초기화합니다.
 * 
 * @param pController 전류 제어기 인스턴스 포인터
 * @param gainKp 비례 이득
 * @param gainKi 적분 이득
 * @param samplingTimeSec 제어 샘플링 주기 [초]
 */
void CurrentController_Init(CurrentController* pController, float gainKp, float gainKi, float samplingTimeSec);

/**
 * @brief 매 제어 주기마다 전류 제어 루프를 실행하고, 최종 SVPWM Duty를 계산합니다.
 * 
 * @param pController 전류 제어기 인스턴스 포인터
 * @param pInput 전류 제어 입력 파라미터 구조체 포인터
 * @return SVPWM_t 3상 듀티 결과값 구조체
 */
SVPWM_t CurrentController_Update(
    CurrentController* pController,
    const CurrentControllerInput* pInput
);

#endif /* CURRENT_CONTROLLER_H_ */
/**< end of file */
