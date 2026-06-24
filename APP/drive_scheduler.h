/**
 * @file    drive_scheduler.h
 * @author  sinyeop-go (tigergo98@gmail.com)
 * @brief   멀티레이트 스케줄러 — 62.5μs 기본 박동 + 데시메이션(전류>속도>위치)
 * @version 0.1
 * @date    2026-06-17
 * @copyright Copyright (c) 2026
 *
 * 실제 MCU의 ADC 인터럽트 구조의 시뮬 대응물. 매 기본 박동(62.5μs, 16kHz)마다 전류
 * ISR을 호출하고, 카운터 데시메이션으로 속도(÷2, 8kHz)·위치(÷4, 4kHz) 루프를 솎는다.
 * 외측 루프 본체는 hook 함수포인터(NULL 허용) — feat-cascade-loops 가 채운다.
 * 순수 C·정적 상태. 설계: docs/Design/discrete-timing.md.
 */
#ifndef APP_DRIVE_SCHEDULER_H_
#define APP_DRIVE_SCHEDULER_H_

#ifdef __cplusplus
extern "C" {
#endif

/*------------------------------------------------------------------------------
------    Includes
------------------------------------------------------------------------------*/
#include "drive_core.h"

/*------------------------------------------------------------------------------
------    Defines and Types
------------------------------------------------------------------------------*/
/**
 * @brief 멀티레이트 스케줄러 상태.
 */
typedef struct {
    DriveCore_t* pCore;             ///< 구동할 드라이브 코어
    unsigned     speedDivider;      ///< 속도 루프 분주 (2 → 8kHz)
    unsigned     positionDivider;   ///< 위치 루프 분주 (4 → 4kHz)
    unsigned     tickCounter;       ///< 누적 기본 박동 수

    void (*speedLoopHook)(DriveCore_t* pCore);     ///< 속도 루프(NULL 허용)
    void (*positionLoopHook)(DriveCore_t* pCore);  ///< 위치 루프(NULL 허용)
} DriveScheduler_t;

/*------------------------------------------------------------------------------
------    Global Functions
------------------------------------------------------------------------------*/
/**
 * @brief 스케줄러 초기화. hook은 NULL로 둔다(외부에서 등록).
 * @param speedDivider    속도 루프 분주(0이면 비활성)
 * @param positionDivider 위치 루프 분주(0이면 비활성)
 */
void DriveScheduler_Init(DriveScheduler_t* pScheduler, DriveCore_t* pCore,
                         unsigned speedDivider, unsigned positionDivider);

/**
 * @brief 한 기본 박동(62.5μs): 데시메이션된 외측 루프(위치→속도) + 전류 ISR.
 * @note  외측이 내측 지령을 갱신(표준 캐스케이드 순서). 센서는 전류 ISR 내부 취득.
 */
void DriveScheduler_Tick(DriveScheduler_t* pScheduler);

#ifdef __cplusplus
}
#endif

#endif /* APP_DRIVE_SCHEDULER_H_ */
/**< end of file */
