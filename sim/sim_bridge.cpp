/**
 * @file    sim_bridge.cpp
 * @author  sinyeop-go (tigergo98@gmail.com)
 * @brief   시뮬 플랫폼 계층 — 센서 에뮬(물리→raw 주입) + DriveApp ISR + 작동(듀티→상전압)
 * @version 0.2
 * @date    2026-06-18
 * @copyright Copyright (c) 2026
 *
 * 펌웨어(DriveApp)는 MCU와 동일하게 사용하고, 드라이버 바인딩만 mock(simBindDrivers).
 * SimBridge 는 "실제 ADC/모터 하드웨어"의 대역: 한 가상 ADC-EOC 박동마다
 *   plant→raw 주입(ADC) → DriveApp_OnAdcEoc → 캡처 듀티→상전압(인버터) → plant 적분.
 */

/*------------------------------------------------------------------------------
------    Includes
------------------------------------------------------------------------------*/
#include "sim_bridge.hpp"

#include <cmath>
#include <cstdint>

extern "C" {
#include "DAL/drivers.h"
#include "mocks/mock_current.h"
#include "mocks/mock_encoder.h"
#include "mocks/mock_vdc.h"
#include "mocks/mock_temp.h"
#include "mocks/mock_gatedriver.h"
}

namespace sim {

namespace {
constexpr double kTwoPi = 6.283185307179586;
float s_simTempGain = 0.1f;   ///< 온도 변환 게인(°C/ADC) — mock 변환 컨텍스트 + 역변환 공유

/** @brief float 물리 → uint16 raw로 클램프 변환. */
uint16_t toRawAdc(double value) {
    long r = std::lround(value);
    if (r < 0) r = 0;
    if (r > 65535) r = 65535;
    return static_cast<uint16_t>(r);
}
}  // namespace

/**
 * @brief 시뮬 플랫폼 드라이버 바인딩(DriveBindDriversFn). 모든 DAL에 mock 등록 + 활성화.
 *        MCU 에선 이 자리에 register_*_<target>(벤더 HAL) 바인딩이 들어간다.
 */
extern "C" {
static void simBindDrivers(DriveCore_t* core) {
    // 전류 ×3: mock readRaw + 채널 인덱스(pInstance) + 선형 변환
    for (unsigned i = 0; i < DRIVE_CORE_PHASE_COUNT; ++i) {
        register_current_mock(&core->phaseCurrent[i]);
        core->phaseCurrent[i].pInstance       = reinterpret_cast<void*>(static_cast<uintptr_t>(i));
        core->phaseCurrent[i].convertRawToAmps = Mock_Current_LinearConvert;
    }
    // 엔코더
    register_encoder_mock(&core->encoder);
    if (core->encoder.init != nullptr) {
        core->encoder.init(&core->encoder);
    }
    // VDC
    register_vdc_mock(&core->vdc);
    // 온도 (선형 변환 + 게인 컨텍스트)
    register_temp_mock(&core->temp);
    core->temp.convertRawToTemp   = Mock_Temp_LinearConvert;
    core->temp.pConversionContext = &s_simTempGain;
    // 게이트드라이버 + 출력 활성화
    register_gatedriver_mock(&core->gateDriver);
    GateDriver_Enable(&core->gateDriver);
}
}  // extern "C"

double dutyToPhaseVoltage(float duty, double vdcVolt) {
    return (static_cast<double>(duty) - 0.5) * vdcVolt;
}

SimBridge::SimBridge(float gainKp, float gainKi, float samplingTimeSec,
                     unsigned polePairs, double dcLinkVoltageVolt)
    : dcLinkVoltageVolt_(dcLinkVoltageVolt) {
    // ① 드라이브 초기화 (MCU main 진입 직후와 동일): 코어 + 드라이버 등록(mock) + 스케줄러.
    DriveApp_Init(&app_, &simBindDrivers, gainKp, gainKi, samplingTimeSec, polePairs);
}

void SimBridge::setTargetCurrent(float targetIdAmp, float targetIqAmp) {
    DriveApp_SetTargetCurrent(&app_, targetIdAmp, targetIqAmp);
}

void SimBridge::setDcLinkVoltage(double volt) { dcLinkVoltageVolt_ = volt; }
void SimBridge::setTemperature(double celsius) { temperatureCelsius_ = celsius; }

void SimBridge::configureSpeedLoop(float gainKp, float gainKi, float limitIqAmp) {
    DriveApp_ConfigureSpeedLoop(&app_, gainKp, gainKi, limitIqAmp);
}

void SimBridge::configurePositionLoop(float gainKp, float gainKi, float limitVelRadSec) {
    DriveApp_ConfigurePositionLoop(&app_, gainKp, gainKi, limitVelRadSec);
}

void SimBridge::setTargetVelocity(double radSec) {
    DriveApp_SetTargetVelocity(&app_, static_cast<float>(radSec));
}
void SimBridge::setTargetPosition(double rad) {
    DriveApp_SetTargetPosition(&app_, static_cast<float>(rad));
}

plant::PlantInput SimBridge::operator()(unsigned /*stepIndex*/, double /*tSec*/,
                                        const plant::PlantOutput& prevOutput) {
    DriveCore_t& core = app_.core;

    // ── 1) ADC 하드웨어 대역: plant 물리량 → raw 센서값 역변환 후 mock 주입 ──
    const float curGain   = core.phaseCurrent[0].gainAmpsPerAdc;  // (raw-offset)·gain
    const float curOffset = core.phaseCurrent[0].offsetAdc;
    const double phaseAmp[DRIVE_CORE_PHASE_COUNT] = {
        prevOutput.phaseCurrentUamp, prevOutput.phaseCurrentVamp, prevOutput.phaseCurrentWamp};
    for (unsigned i = 0; i < DRIVE_CORE_PHASE_COUNT; ++i) {
        Mock_Current_SetRawAdc(static_cast<uint8_t>(i),
                               toRawAdc(phaseAmp[i] / curGain + curOffset));
    }

    // 엔코더: θ_m[rad] → 펄스(싱글턴 wrap). DAL이 누적·속도 복원.
    const uint32_t ppr = core.encoder.pulsePerRev;
    long pulse = std::lround(prevOutput.mechAngleRad * static_cast<double>(ppr) / kTwoPi);
    if (ppr > 0) {
        pulse %= static_cast<long>(ppr);
        if (pulse < 0) pulse += static_cast<long>(ppr);
    }
    Mock_Encoder_SetRawData(static_cast<int32_t>(pulse), 0);

    // VDC / 온도
    Mock_VDC_SetRawAdc(toRawAdc((dcLinkVoltageVolt_ - core.vdc.offset) / core.vdc.gain));
    Mock_Temp_SetRawAdc(toRawAdc(temperatureCelsius_ / static_cast<double>(s_simTempGain)));

    // ── 2) ADC 변환완료(62.5μs) ISR: 센서 snap → 위치 → 속도 → 토크(전류) → 듀티 ──
    DriveApp_OnAdcEoc(&app_);

    // ── 3) 인버터 하드웨어 대역: 캡처 듀티 → 상전압. gate 차단 시 0(coast) ──
    plant::PlantInput in{};
    in.dcLinkVoltageVolt = dcLinkVoltageVolt_;
    if (core.gateDriver.isGateEnabled) {
        const PwmDuty_t duty = Mock_GateDriver_GetLastDuty();
        in.phaseVoltageUvolt = dutyToPhaseVoltage(duty.dutyU, dcLinkVoltageVolt_);
        in.phaseVoltageVvolt = dutyToPhaseVoltage(duty.dutyV, dcLinkVoltageVolt_);
        in.phaseVoltageWvolt = dutyToPhaseVoltage(duty.dutyW, dcLinkVoltageVolt_);
    }
    return in;
}

}  // namespace sim
/**< end of file */
