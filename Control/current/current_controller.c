/**
 * @file current_controller.c
 * @author Sinyeop-Go (tigergo98@gmail.com)
 * @brief Current Controller implementation for FOC motor control
 * @version 0.1
 * @date 2026-05-19
 *
 * @copyright Copyright (c) 2026
 *
 */
/*------------------------------------------------------------------------------
------
------    Includes
------
------------------------------------------------------------------------------*/
#include "current_controller.h"
#include <stddef.h>

/*------------------------------------------------------------------------------
------
------    Defines and Types
------
------------------------------------------------------------------------------*/
#define DEFAULT_LIMIT_VOLTAGE   (24.0f)
#define SQRT_THREE_INV          (0.577350269f) // 1.0 / sqrt(3)

/*------------------------------------------------------------------------------
------
------    Global Functions
------
------------------------------------------------------------------------------*/
void CurrentController_Init(CurrentController* pController, float gainKp, float gainKi, float samplingTimeSec) {
    if (pController == NULL) {
        return;
    }

    pController->samplingTimeSec = samplingTimeSec;
    pController->limitMaxOutputVoltageVolt = DEFAULT_LIMIT_VOLTAGE;
    
    // 입력 모니터링 변수 구조체 초기화
    pController->input = (CurrentControllerInput){0};

    // d축, q축 PI 제어기 초기화 (Kd = 0.0f)
    PID_Init(&pController->pidId, gainKp, gainKi, 0.0f, samplingTimeSec, DEFAULT_LIMIT_VOLTAGE);
    PID_Init(&pController->pidIq, gainKp, gainKi, 0.0f, samplingTimeSec, DEFAULT_LIMIT_VOLTAGE);
}

SVPWM_t CurrentController_Update(
    CurrentController* pController,
    const CurrentControllerInput* pInput
) {
    SVPWM_t fallbackPwm = {0.0f, 0.0f, 0.0f, 0};

    // 널 포인터 및 Zero Vdc 예외 방어
    if (pController == NULL || pInput == NULL) {
        return fallbackPwm;
    }

    // 상태 저장 (구조체 직접 복사)
    pController->input = *pInput;

    // DC 링크 전압이 비정상일 경우 연산을 중단하고 안전 정지 (Duty 0.0f)
    if (pInput->dcLinkVoltageVdc <= 0.0f) {
        return fallbackPwm;
    }

    // 1. 최대 선형 전압 한계 계산 (Vdc / sqrt(3))
    float maxExpectedLimit = pInput->dcLinkVoltageVdc * SQRT_THREE_INV;
    pController->limitMaxOutputVoltageVolt = maxExpectedLimit;

    // 2. PI 제어기 출력 한계(Saturation) 동적 갱신
    pController->pidId.output_limit = maxExpectedLimit;
    pController->pidIq.output_limit = maxExpectedLimit;

    // 3. FOC 순방향 Clarke 변환
    ABC_t currents;
    currents.a = pInput->actualCurrentUamp;
    currents.b = pInput->actualCurrentVamp;
    currents.c = pInput->actualCurrentWamp;
    AlphaBeta_t abCurr = FOC_Clark(currents);

    // 4. FOC 순방향 Park 변환
    AlphaBeta_t abCurrShifted = abCurr; 
    DQ_t dqCurr = FOC_Park(abCurrShifted, pInput->rotorAngleRad);

    // 5. PI 전류 제어 루프 (inner loop) 연산
    float vdVolt = PID_Step(&pController->pidId, pInput->targetIdAmp, dqCurr.d);
    float vqVolt = PID_Step(&pController->pidIq, pInput->targetIqAmp, dqCurr.q);

    // 6. FOC 역방향 Park 변환
    DQ_t dqVolt = {vdVolt, vqVolt};
    AlphaBeta_t abVolt = FOC_InvPark(dqVolt, pInput->rotorAngleRad);

    // 7. SVPWM 변조 수행 및 최종 3상 듀티 반환
    SVPWM_t pwmOut = FOC_SVPWM(abVolt, pInput->dcLinkVoltageVdc);
    return pwmOut;
}
