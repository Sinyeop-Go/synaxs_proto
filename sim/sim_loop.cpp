/**
 * @file    sim_loop.cpp
 * @author  sinyeop-go (tigergo98@gmail.com)
 * @brief   고정 dt 틱 루프 + CSV 내보내기 구현 (C++, 시뮬 전용)
 * @version 0.1
 * @date    2026-06-15
 * @copyright Copyright (c) 2026
 */
#include "sim_loop.hpp"

#include <cstdio>

namespace sim {

std::vector<SimSample> runSimLoop(plant::IMotorPlant&       motorPlant,
                                  const plant::MotorParams& params,
                                  const SimConfig&          config,
                                  const InputProvider&      inputProvider) {
    std::vector<SimSample> samples;

    // 방어: 무효 설정/제공자면 빈 결과
    if (config.stepCount == 0 || config.dtSec <= 0.0 || !inputProvider) {
        return samples;
    }

    motorPlant.reset(params);
    samples.reserve(config.stepCount);

    double tSec = 0.0;
    plant::PlantOutput prevOutput{};  // 첫 틱 피드백 = 정지 상태(zero-init)
    for (unsigned i = 0; i < config.stepCount; ++i) {
        const plant::PlantInput  in  = inputProvider(i, tSec, prevOutput);
        const plant::PlantOutput out = motorPlant.step(in, config.dtSec);
        tSec += config.dtSec;
        prevOutput = out;

        SimSample sample;
        sample.tSec   = tSec;
        sample.input  = in;
        sample.output = out;
        samples.push_back(sample);
    }
    return samples;
}

bool writeCsv(const std::vector<SimSample>& samples, const std::string& path) {
    std::FILE* fp = std::fopen(path.c_str(), "w");
    if (fp == nullptr) {
        return false;
    }

    std::fprintf(fp,
                 "tSec,vUvolt,vVvolt,vWvolt,"
                 "mechAngleRad,mechVelocityRadSec,"
                 "iUamp,iVamp,iWamp,torqueNm\n");

    for (const SimSample& s : samples) {
        std::fprintf(fp,
                     "%.9g,%.9g,%.9g,%.9g,%.9g,%.9g,%.9g,%.9g,%.9g,%.9g\n",
                     s.tSec,
                     s.input.phaseVoltageUvolt,
                     s.input.phaseVoltageVvolt,
                     s.input.phaseVoltageWvolt,
                     s.output.mechAngleRad,
                     s.output.mechVelocityRadSec,
                     s.output.phaseCurrentUamp,
                     s.output.phaseCurrentVamp,
                     s.output.phaseCurrentWamp,
                     s.output.torqueNm);
    }

    std::fclose(fp);
    return true;
}

}  // namespace sim
