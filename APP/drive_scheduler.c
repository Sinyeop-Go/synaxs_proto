/**
 * @file    drive_scheduler.c
 * @author  sinyeop-go (tigergo98@gmail.com)
 * @brief   멀티레이트 스케줄러 구현 (순수 C)
 * @version 0.1
 * @date    2026-06-17
 * @copyright Copyright (c) 2026
 */

/*------------------------------------------------------------------------------
------    Includes
------------------------------------------------------------------------------*/
#include "drive_scheduler.h"

#include <stddef.h>

/*------------------------------------------------------------------------------
------    Global Functions
------------------------------------------------------------------------------*/
void DriveScheduler_Init(DriveScheduler_t* pScheduler, DriveCore_t* pCore,
                         unsigned speedDivider, unsigned positionDivider) {
    if (pScheduler == NULL) {
        return;
    }
    pScheduler->pCore            = pCore;
    pScheduler->speedDivider     = speedDivider;
    pScheduler->positionDivider  = positionDivider;
    pScheduler->tickCounter      = 0;
    pScheduler->speedLoopHook    = NULL;
    pScheduler->positionLoopHook = NULL;
}

void DriveScheduler_Tick(DriveScheduler_t* pScheduler) {
    if (pScheduler == NULL || pScheduler->pCore == NULL) {
        return;
    }

    // ① 센서 1회 읽기 (스냅샷). 이후 모든 루프가 이 값을 공유.
    DriveCore_ReadSensors(pScheduler->pCore);

    // ② 외측 루프(느림 → 빠름): 위치 → 속도. 스냅샷 센서로 내측 지령 갱신.
    //    현재 모드에 포함된 루프만 실행한다(분주 박자 + 훅 NULL + mode 게이팅).
    const DriveMode_t mode = pScheduler->pCore->mode;
    const bool runPosition = (mode == DRIVE_MODE_POSITION);
    const bool runSpeed    = (mode == DRIVE_MODE_POSITION || mode == DRIVE_MODE_VELOCITY);

    if (runPosition &&
        pScheduler->positionDivider > 0U &&
        (pScheduler->tickCounter % pScheduler->positionDivider) == 0U &&
        pScheduler->positionLoopHook != NULL) {
        pScheduler->positionLoopHook(pScheduler->pCore);
    }
    if (runSpeed &&
        pScheduler->speedDivider > 0U &&
        (pScheduler->tickCounter % pScheduler->speedDivider) == 0U &&
        pScheduler->speedLoopHook != NULL) {
        pScheduler->speedLoopHook(pScheduler->pCore);
    }

    // ③ 전류 제어 (매 기본 박동): 스냅샷 → FOC → 듀티 출력
    DriveCore_CurrentControl(pScheduler->pCore);

    pScheduler->tickCounter++;
}
/**< end of file */
