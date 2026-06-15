/**
 * @file    sim_runner.cpp
 * @author  sinyeop-go (tigergo98@gmail.com)
 * @brief   시뮬 실행 entry — DummyPlant로 고정 dt 루프를 돌려 CSV 출력
 * @version 0.1
 * @date    2026-06-15
 * @copyright Copyright (c) 2026
 *
 * 사용법: ./sim_runner [출력CSV경로]   (기본: sim_output.csv)
 * 출력 CSV는 scripts/plot_sim.py 로 파형 확인(디버깅 보조).
 */
#include <cstdio>
#include <string>
#include <vector>

#include "dummy_plant.hpp"
#include "sim_loop.hpp"

int main(int argc, char** argv) {
    const std::string outPath = (argc > 1) ? argv[1] : "sim_output.csv";

    plant::MotorParams params;
    params.inertiaKgM2 = 0.001;
    params.frictionNms = 0.0005;
    params.polePairs   = 4;

    sim::DummyPlant plantModel;

    sim::SimConfig config;
    config.stepCount = 2000;
    config.dtSec     = 1e-4;  // 0.1 ms

    // 개루프 데모 입력: U상에 스텝 전압 인가
    const sim::InputProvider inputProvider = [](unsigned, double) {
        plant::PlantInput in;
        in.phaseVoltageUvolt = 1.0;   // 스텝 전압 [V]
        in.dcLinkVoltageVolt = 24.0;
        return in;
    };

    const std::vector<sim::SimSample> samples =
        sim::runSimLoop(plantModel, params, config, inputProvider);

    if (!sim::writeCsv(samples, outPath)) {
        std::fprintf(stderr, "CSV 쓰기 실패: %s\n", outPath.c_str());
        return 1;
    }
    std::printf("시뮬 완료: %zu 틱, CSV -> %s\n", samples.size(), outPath.c_str());
    return 0;
}
