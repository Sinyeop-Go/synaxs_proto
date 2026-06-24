/**
 * @file    drive_core.h
 * @author  sinyeop-go (tigergo98@gmail.com)
 * @brief   드라이브 코어 — 모든 센서/출력 DAL을 경유하는 순수 C FOC 제어 코어
 * @version 0.2
 * @date    2026-06-17
 * @copyright Copyright (c) 2026
 *
 * 미래의 MCU main/ADC-ISR 본체. 하드웨어를 DAL 함수포인터로만 만진다(전류×3·엔코더·
 * VDC·온도·게이트드라이버). 시뮬=mock 바인딩, MCU=HAL 바인딩, 본 코어 코드는 불변.
 * malloc 금지·정적 상태·float. 한 박동은 [센서 1회 읽기 → (외측 루프) → 전류 제어]로
 * 나뉘며, 멀티레이트 외측 루프 호출은 DriveScheduler가 오케스트레이션한다. 센서는 박동당
 * 1회 읽어 스냅샷에 저장하고 그 스텝의 모든 루프가 공유한다.
 * 설계: docs/Design/drive-core-faithful-dal.md, discrete-timing.md, cascade-loops.md.
 */
#ifndef APP_DRIVE_CORE_H_
#define APP_DRIVE_CORE_H_

#ifdef __cplusplus
extern "C" {
#endif

/*------------------------------------------------------------------------------
------    Includes
------------------------------------------------------------------------------*/
#include "current/current.h"
#include "encoder/encoder.h"
#include "vdc/vdc.h"
#include "temp/temp.h"
#include "gatedriver/gatedriver.h"
#include "current/current_controller.h"

/*------------------------------------------------------------------------------
------    Defines and Types
------------------------------------------------------------------------------*/
#define DRIVE_CORE_PHASE_COUNT 3U   ///< U, V, W 3상

/**
 * @brief 제어 모드 — 활성화되는 캐스케이드 루프 집합을 결정한다(스케줄러가 게이팅).
 */
typedef enum {
    DRIVE_MODE_CURRENT  = 0,  ///< 토크: 전류 루프만 (targetIq 직접 지령)
    DRIVE_MODE_VELOCITY = 1,  ///< 속도: 속도 + 전류
    DRIVE_MODE_POSITION = 2,  ///< 위치: 위치 + 속도 + 전류
} DriveMode_t;

/**
 * @brief 드라이브 코어 컨텍스트 — 모든 DAL 인스턴스 + FOC/캐스케이드 제어기 + 센서 스냅샷.
 */
typedef struct {
    CurrentInterface_t    phaseCurrent[DRIVE_CORE_PHASE_COUNT]; ///< U,V,W 전류 DAL
    encoder_t             encoder;        ///< 엔코더 DAL (θ_m, ω_m)
    VdcInterface_t        vdc;            ///< DC 링크 전압 DAL
    TempInterface_t       temp;           ///< 온도 DAL (보호)
    GateDriverInterface_t gateDriver;     ///< 게이트드라이버 DAL (PWM 듀티 출력)
    CurrentController     controller;     ///< FOC 전류 PI 제어기

    DriveMode_t mode;          ///< 현재 제어 모드(스케줄러가 외측 루프 게이팅에 사용)
    unsigned polePairs;        ///< 극쌍수 P (θ_e = P·θ_m)
    float    samplingTimeSec;  ///< 전류 제어 주기 [s]
    float    targetIdAmp;      ///< d축 전류 지령 [A]
    float    targetIqAmp;      ///< q축 전류 지령 [A] (속도 루프가 구동)

    // 캐스케이드 외측 루프 (스케줄러 hook이 데시메이션 호출)
    PID_Controller_t pidSpeed;        ///< 속도 PI (출력=i_q 지령)
    PID_Controller_t pidPosition;     ///< 위치 PI (출력=속도 지령)
    float targetPositionRad;          ///< 위치 지령 [rad]
    float targetVelocityRadSec;       ///< 속도 지령 [rad/s] (위치 루프 출력 또는 직접 지령)

    // 센서 스냅샷 — DriveCore_ReadSensors가 박동당 1회 갱신, 그 스텝의 모든 루프가 공유
    float snapPhaseCurrentAmp[DRIVE_CORE_PHASE_COUNT]; ///< 상전류 [A]
    float snapMechAngleRad;           ///< 기계각 θ_m [rad]
    float snapMechVelRadSec;          ///< 기계 각속도 ω_m [rad/s]
    float snapDcLinkVolt;             ///< DC 링크 전압 [V]

    bool  protectionTripped;          ///< 직전 박동 보호(OVP/UVP/OTP/OSP) 작동 여부(진단)
} DriveCore_t;

/*------------------------------------------------------------------------------
------    Global Functions
------------------------------------------------------------------------------*/
/**
 * @brief 정책(이득·한계·교정·엔코더 해상도·제어기)을 설정한다.
 * @note  하드웨어 함수포인터(readRaw·convertRaw·writeDuty·pInstance)는 설정하지 않는다 —
 *        그 바인딩은 외부(시뮬 브리지 또는 보드 init)가 DRIVER_REGISTER 로 수행한다.
 */
void DriveCore_Init(DriveCore_t* pCore, float gainKp, float gainKi,
                    float samplingTimeSec, unsigned polePairs);

/** @brief dq 전류 지령 설정 [A]. */
void DriveCore_SetTargetCurrent(DriveCore_t* pCore, float targetIdAmp, float targetIqAmp);

/** @brief 속도 PI 초기화 (출력=i_q 지령, 한계=최대전류 [A], loopTsSec=속도 루프 주기). */
void DriveCore_InitSpeedLoop(DriveCore_t* pCore, float gainKp, float gainKi,
                             float limitIqAmp, float loopTsSec);
/** @brief 위치 PI 초기화 (출력=속도 지령, 한계=최대속도 [rad/s], loopTsSec=위치 루프 주기). */
void DriveCore_InitPositionLoop(DriveCore_t* pCore, float gainKp, float gainKi,
                                float limitVelRadSec, float loopTsSec);
/** @brief 속도 지령 설정 [rad/s] (속도 모드). */
void DriveCore_SetTargetVelocity(DriveCore_t* pCore, float targetVelocityRadSec);
/** @brief 위치 지령 설정 [rad] (위치 모드). */
void DriveCore_SetTargetPosition(DriveCore_t* pCore, float targetPositionRad);

/**
 * @brief 제어 모드를 런타임 전환한다(무충격). 새 모드에서 활성화되는 외측 루프의
 *        적분기를 리셋하고 목표를 현재 측정 스냅샷으로 씨딩(오차 0)하여 출력 점프를 막는다.
 * @note  속도와 무관하게 즉시 전환한다. 권장 절차는 정지 후 전환(백그라운드/DS402 담당).
 *        mode 쓰기를 맨 마지막에 수행하여 ISR 원자성을 보장한다.
 */
void DriveCore_SetMode(DriveCore_t* pCore, DriveMode_t newMode);

/**
 * @brief 센서 DAL을 박동당 1회 읽어 스냅샷(전류·θ·ω·Vdc)에 저장 + 보호 판정.
 * @note  외측 루프·전류 제어는 이 스냅샷만 사용한다(센서 재read 없음). 보호 작동 시
 *        GateDriver_Disable. DriveScheduler_Tick 이 박동 시작에서 호출한다.
 */
void DriveCore_ReadSensors(DriveCore_t* pCore);

/** @brief 속도 루프: 스냅샷 ω → i_q 지령. 스케줄러 speedLoopHook 으로 등록(데시메이션). */
void DriveCore_SpeedLoopHook(DriveCore_t* pCore);
/** @brief 위치 루프: 스냅샷 θ → 속도 지령. 스케줄러 positionLoopHook 으로 등록(데시메이션). */
void DriveCore_PositionLoopHook(DriveCore_t* pCore);

/**
 * @brief 전류 제어: 스냅샷 전류·θ_e·Vdc → FOC → SVPWM → 게이트드라이버 듀티 출력.
 * @note  매 박동 호출(16kHz). DriveCore_ReadSensors 이후에 호출되어야 한다.
 */
void DriveCore_CurrentControl(DriveCore_t* pCore);

#ifdef __cplusplus
}
#endif

#endif /* APP_DRIVE_CORE_H_ */
/**< end of file */
