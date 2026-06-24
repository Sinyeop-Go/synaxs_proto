/**
 * @file    sim_runner.cpp
 * @author  sinyeop-go (tigergo98@gmail.com)
 * @brief   시뮬 실행 entry — SimBridge(모든 DAL 경유 FOC) + PmsmPlant 폐루프 → CSV
 * @version 0.4
 * @date    2026-06-17
 * @copyright Copyright (c) 2026
 *
 * 사용법: ./sim_runner [출력CSV경로]   (기본: sim_output.csv)
 * 드라이브 C 코어(DriveCore ISR)가 전류×3·엔코더·VDC·온도·게이트드라이버 DAL을 모두
 * 경유. 시뮬 브리지가 plant↔mock 센서 에뮬레이션. 출력 CSV는 scripts/plot_sim.py 로 확인.
 */
#include <cstdio>
#include <functional>
#include <string>
#include <vector>

#include "motor_presets.hpp"
#include "pmsm_plant.hpp"
#include "sim_bridge.hpp"
#include "sim_loop.hpp"

int main(int argc, char** argv) {
    const std::string outPath = (argc > 1) ? argv[1] : "sim_output.csv";

    const plant::MotorParams params = plant::spmsmPreset();
    const double dcLinkVoltageVolt  = 24.0;

    plant::PmsmPlant plantModel;

    sim::SimBridge bridge(/*Kp=*/2.0f, /*Ki=*/200.0f, /*Ts=*/62.5e-6f,
                          params.polePairs, dcLinkVoltageVolt);
    bridge.setTargetCurrent(/*id=*/0.0f, /*iq=*/1.0f);

    sim::SimConfig config;
    config.stepCount = 3200;
    config.dtSec     = 62.5e-6;  // 62.5 μs (16kHz 전류 주기)

    const std::vector<sim::SimSample> samples =
        sim::runSimLoop(plantModel, params, config, std::ref(bridge));

    if (!sim::writeCsv(samples, outPath)) {
        std::fprintf(stderr, "CSV 쓰기 실패: %s\n", outPath.c_str());
        return 1;
    }
    std::printf("시뮬 완료: %zu 틱, CSV -> %s\n", samples.size(), outPath.c_str());
    return 0;
}
