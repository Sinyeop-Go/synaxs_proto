/**
 * @file    sim_bridge.hpp
 * @author  sinyeop-go (tigergo98@gmail.com)
 * @brief   시뮬 브리지 — plant ↔ (모든 DAL mock) ↔ 드라이브 C 코어 결선 (SimulationBridge)
 * @version 0.1
 * @date    2026-06-17
 * @copyright Copyright (c) 2026
 *
 * 시뮬 플랫폼 계층 = "실제 ADC/모터 하드웨어"의 대역(代役). 한 가상 ADC-EOC 박동:
 *   plant 물리값 → raw 센서값 역변환 후 mock 주입(=ADC 변환 결과) →
 *   DriveApp_OnAdcEoc(센서 snap → 위치 → 속도 → 토크(전류) 제어 → 듀티) →
 *   게이트드라이버 캡처 듀티 → 상전압(=인버터) → plant 적분.
 * 펌웨어(DriveApp)는 MCU와 동일, 드라이버 바인딩만 mock(simBindDrivers).
 * mock↔HAL 교체가 전 채널에서 성립(메모리: sim-must-use-all-dals).
 * 설계: docs/Design/drive-core-faithful-dal.md. 구조: APP/drive_app.h.
 */
#ifndef SINAXIS_SIM_SIM_BRIDGE_HPP
#define SINAXIS_SIM_SIM_BRIDGE_HPP

/*------------------------------------------------------------------------------
------    Includes
------------------------------------------------------------------------------*/
#include "imotorplant.hpp"

extern "C" {
#include "drive_app.h"
}

namespace sim {

/*------------------------------------------------------------------------------
------    Global Functions
------------------------------------------------------------------------------*/
/** @brief 인버터 seam: 정규화 듀티(0~1) → 상전압 [V]. v = (duty - 0.5)·Vdc. */
double dutyToPhaseVoltage(float duty, double vdcVolt);

/*------------------------------------------------------------------------------
------    Defines and Types
------------------------------------------------------------------------------*/
/**
 * @brief 드라이브 C 코어를 모든 DAL mock과 묶어 sim InputProvider 로 노출하는 브리지.
 */
class SimBridge {
public:
    SimBridge(float gainKp, float gainKi, float samplingTimeSec,
              unsigned polePairs, double dcLinkVoltageVolt);

    /** @brief dq 전류 지령 [A]. */
    void setTargetCurrent(float targetIdAmp, float targetIqAmp);
    /** @brief 시뮬 제공 DC 링크 전압 [V] (VDC DAL로 주입). */
    void setDcLinkVoltage(double volt);
    /** @brief 시뮬 제공 온도 [°C] (온도 DAL로 주입). */
    void setTemperature(double celsius);

    /** @brief 속도 루프(8kHz) 구성 + 스케줄러 hook 등록. 출력 한계=최대 i_q [A]. */
    void configureSpeedLoop(float gainKp, float gainKi, float limitIqAmp);
    /** @brief 위치 루프(4kHz) 구성 + 스케줄러 hook 등록. 출력 한계=최대 속도 [rad/s]. */
    void configurePositionLoop(float gainKp, float gainKi, float limitVelRadSec);
    /** @brief 속도 지령 [rad/s]. */
    void setTargetVelocity(double radSec);
    /** @brief 위치 지령 [rad]. */
    void setTargetPosition(double rad);
    /** @brief 제어 모드 런타임 전환(무충격). */
    void setMode(DriveMode_t mode) { DriveApp_SetMode(&app_, mode); }

    /** @brief DS402 Controlword(0x6040) 설정(마스터 명령). */
    void setControlword(uint16_t controlword) { DriveApp_SetControlword(&app_, controlword); }
    /** @brief DS402 Statusword(0x6041) 조회. */
    uint16_t getStatusword() const { return DriveApp_GetStatusword(&app_); }
    /** @brief DS402 Modes of Operation(0x6060) 설정 → 모드 전환. */
    void setModeOfOperation(int8_t modeOfOperation) { DriveApp_SetModeOfOperation(&app_, modeOfOperation); }

    /** @brief 드라이브 코어 상태 조회(테스트 검증용). */
    const DriveCore_t& core() const { return app_.core; }

    /** @brief 백그라운드 슈퍼루프 1스텝(MCU while(1) 대응). */
    void backgroundStep() { DriveApp_BackgroundStep(&app_); }

    /**
     * @brief 한 가상 ADC-EOC 박동(InputProvider 형태): 센서 주입(=ADC) → DriveApp_OnAdcEoc
     *        (snap→위치→속도→토크) → 듀티→상전압(=인버터) 반환.
     * @param prevOutput 직전 plant 출력(상전류·각)
     */
    plant::PlantInput operator()(unsigned stepIndex, double tSec,
                                 const plant::PlantOutput& prevOutput);

private:
    DriveApp_t  app_{};                       ///< 펌웨어 앱(코어+스케줄러) — MCU와 동일
    double      dcLinkVoltageVolt_;
    double      temperatureCelsius_ = 25.0;  ///< 기본 안전온도
};

}  // namespace sim

#endif  // SINAXIS_SIM_SIM_BRIDGE_HPP
/**< end of file */
