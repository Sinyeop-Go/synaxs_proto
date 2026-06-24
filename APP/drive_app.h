/**
 * @file    drive_app.h
 * @author  sinyeop-go (tigergo98@gmail.com)
 * @brief   드라이브 펌웨어 애플리케이션 계층 — 시뮬/MCU 공유 진입 구조
 * @version 0.1
 * @date    2026-06-18
 * @copyright Copyright (c) 2026
 *
 * 실제 MCU 펌웨어와 ROS 시뮬이 "같은 구조"가 되도록 하는 포터블 C 계층.
 * 순서: ① DriveApp_Init(드라이버 등록 + 코어/스케줄러/루프 초기화)
 *       ② 백그라운드 슈퍼루프(while)에서 DriveApp_BackgroundStep 반복
 *       ③ PWM 동기 ADC 변환완료(62.5μs)마다 DriveApp_OnAdcEoc 실행
 *          = 센서 snap → 위치제어 → 속도제어 → 토크(전류)제어 → PWM 듀티 출력
 *
 * 드라이버 바인딩만 플랫폼별로 다르다(시뮬=mock, MCU=벤더 HAL). 코어 코드는 불변.
 *
 *  --- MCU 펌웨어 main (미래) ---            --- ROS 시뮬 (sinaxis_node) ---
 *  DriveApp_Init(&app, bindHalDrivers, …);   DriveApp_Init(&app, bindMockDrivers, …);
 *  while (1) {                               // ROS spin = 백그라운드 루프
 *      DriveApp_BackgroundStep(&app);        //   DriveApp_BackgroundStep
 *  }                                         // 가상 62.5μs 타이머 = ADC EOC
 *  void ADC1_2_IRQHandler(void) {            //   매 가상틱마다(센서 emul 후)
 *      DriveApp_OnAdcEoc(&app);              //   DriveApp_OnAdcEoc(&app)
 *  }                                         //   (이후 PWM emul → plant 적분)
 */
#ifndef APP_DRIVE_APP_H_
#define APP_DRIVE_APP_H_

#ifdef __cplusplus
extern "C" {
#endif

/*------------------------------------------------------------------------------
------    Includes
------------------------------------------------------------------------------*/
#include "drive_core.h"
#include "drive_scheduler.h"
#include "drive_ds402.h"

/*------------------------------------------------------------------------------
------    Defines and Types
------------------------------------------------------------------------------*/
/**
 * @brief 플랫폼이 DAL 디바이스 드라이버를 등록/활성화하는 콜백.
 *        시뮬: register_*_mock + 변환함수/채널 + GateDriver_Enable.
 *        MCU:  ADC/SPI/TIM 설정 + register_*_<target>(벤더 HAL) + Enable.
 */
typedef void (*DriveBindDriversFn)(DriveCore_t* pCore);

/**
 * @brief 드라이브 애플리케이션 컨텍스트(코어 + 멀티레이트 스케줄러).
 */
typedef struct {
    DriveCore_t      core;       ///< FOC/캐스케이드 + 모든 DAL 인스턴스
    DriveScheduler_t scheduler;  ///< 62.5μs 박동 + ÷2/÷4 데시메이션
    Ds402_t          ds402;      ///< CiA 402 전원/구동 상태머신(백그라운드)
} DriveApp_t;

/*------------------------------------------------------------------------------
------    Global Functions
------------------------------------------------------------------------------*/
/**
 * @brief ① 드라이브 초기화: 코어 init → 드라이버 등록(bind 콜백) → 스케줄러 init.
 * @param bindDrivers 플랫폼 드라이버 바인딩 콜백(시뮬=mock, MCU=HAL). NULL 허용.
 */
void DriveApp_Init(DriveApp_t* pApp, DriveBindDriversFn bindDrivers,
                   float curGainKp, float curGainKi,
                   float samplingTimeSec, unsigned polePairs);

/** @brief 속도 루프(8kHz) 구성 + 스케줄러 hook 등록. */
void DriveApp_ConfigureSpeedLoop(DriveApp_t* pApp, float gainKp, float gainKi, float limitIqAmp);
/** @brief 위치 루프(4kHz) 구성 + 스케줄러 hook 등록. */
void DriveApp_ConfigurePositionLoop(DriveApp_t* pApp, float gainKp, float gainKi, float limitVelRadSec);
/** @brief 토크(전류) 지령 [A] (전류 모드). */
void DriveApp_SetTargetCurrent(DriveApp_t* pApp, float targetIdAmp, float targetIqAmp);
/** @brief 속도 지령 [rad/s] (속도 모드). */
void DriveApp_SetTargetVelocity(DriveApp_t* pApp, float targetVelocityRadSec);
/** @brief 위치 지령 [rad] (위치 모드). */
void DriveApp_SetTargetPosition(DriveApp_t* pApp, float targetPositionRad);

/** @brief 제어 모드 런타임 전환(무충격). DriveCore_SetMode 위임. */
void DriveApp_SetMode(DriveApp_t* pApp, DriveMode_t mode);

/** @brief DS402 Controlword(0x6040) 설정(마스터 명령). */
void DriveApp_SetControlword(DriveApp_t* pApp, uint16_t controlword);
/** @brief DS402 Statusword(0x6041) 조회(드라이브 보고). */
uint16_t DriveApp_GetStatusword(const DriveApp_t* pApp);
/**
 * @brief DS402 Modes of Operation(0x6060) 설정 → DriveMode_t 매핑 후 DriveCore_SetMode.
 *        1/8=PP/CSP→POSITION, 3/9=PV/CSV→VELOCITY, 4/10=TQ/CST→CURRENT. 0x6061 display 갱신.
 */
void DriveApp_SetModeOfOperation(DriveApp_t* pApp, int8_t modeOfOperation);

/**
 * @brief ③ ADC 변환완료(PWM 동기, 62.5μs) ISR 본체.
 *        센서 snap → 위치제어 → 속도제어 → 토크(전류)제어 → 게이트드라이버 듀티 출력.
 *        시뮬=가상 타이머가, MCU=ADC EOC 하드웨어 인터럽트가 호출(동일 함수).
 */
void DriveApp_OnAdcEoc(DriveApp_t* pApp);

/**
 * @brief ② 백그라운드 슈퍼루프 1스텝(통신/상태머신/진단). 현재 비어 있음(후일 DS402).
 */
void DriveApp_BackgroundStep(DriveApp_t* pApp);

#ifdef __cplusplus
}
#endif

#endif /* APP_DRIVE_APP_H_ */
/**< end of file */
