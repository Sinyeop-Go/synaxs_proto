#include <gtest/gtest.h>

#include <cstdio>
#include <string>

#include "dummy_plant.hpp"
#include "sim_loop.hpp"

namespace {

sim::InputProvider constantUvoltInput(double volt) {
    return [volt](unsigned, double, const plant::PlantOutput&) {
        plant::PlantInput in;
        in.phaseVoltageUvolt = volt;
        return in;
    };
}

plant::MotorParams makeParams() {
    plant::MotorParams p;
    p.inertiaKgM2 = 0.001;
    p.frictionNms = 0.0005;
    p.polePairs   = 4;
    return p;
}

sim::SimConfig makeConfig(unsigned stepCount, double dtSec) {
    sim::SimConfig c;
    c.stepCount = stepCount;
    c.dtSec     = dtSec;
    return c;
}

}  // namespace

// 1. 틱 수만큼 스냅샷이 캡처되는지
TEST(SimLoopTest, ProducesRequestedSampleCount) {
    sim::DummyPlant plantModel;
    auto samples = sim::runSimLoop(plantModel, makeParams(), makeConfig(100, 1e-4),
                                   constantUvoltInput(1.0));
    EXPECT_EQ(samples.size(), 100u);
}

// 2. 가상시간이 고정 dt만큼 일정하게 전진하는지
TEST(SimLoopTest, TimeAdvancesByFixedDt) {
    sim::DummyPlant plantModel;
    const double dt = 1e-4;
    auto samples = sim::runSimLoop(plantModel, makeParams(), makeConfig(10, dt),
                                   constantUvoltInput(1.0));
    ASSERT_EQ(samples.size(), 10u);
    for (unsigned i = 0; i < samples.size(); ++i) {
        EXPECT_NEAR(samples[i].tSec, (i + 1) * dt, 1e-12);
    }
}

// 3. 더미 플랜트가 입력에 반응(양의 전압 → 양의 속도/각으로 가속)하는지
TEST(SimLoopTest, DummyPlantAcceleratesUnderPositiveInput) {
    sim::DummyPlant plantModel;
    auto samples = sim::runSimLoop(plantModel, makeParams(), makeConfig(500, 1e-4),
                                   constantUvoltInput(1.0));
    ASSERT_FALSE(samples.empty());
    EXPECT_GT(samples.back().output.mechVelocityRadSec, 0.0);
    EXPECT_GT(samples.back().output.mechAngleRad, 0.0);
}

// 4. 무효 설정 방어 (stepCount=0 또는 dt<=0 → 빈 결과)
TEST(SimLoopTest, InvalidConfigReturnsEmpty) {
    sim::DummyPlant plantModel;
    auto params = makeParams();
    EXPECT_TRUE(sim::runSimLoop(plantModel, params, makeConfig(0, 1e-4),
                                constantUvoltInput(1.0)).empty());
    EXPECT_TRUE(sim::runSimLoop(plantModel, params, makeConfig(10, 0.0),
                                constantUvoltInput(1.0)).empty());
}

// 5. CSV 내보내기: 파일 생성 + 헤더 1줄 + 샘플당 1줄
TEST(SimLoopTest, WriteCsvCreatesHeaderAndRows) {
    sim::DummyPlant plantModel;
    auto samples = sim::runSimLoop(plantModel, makeParams(), makeConfig(20, 1e-4),
                                   constantUvoltInput(1.0));

    const std::string path = "test_sim_loop_output.csv";
    ASSERT_TRUE(sim::writeCsv(samples, path));

    std::FILE* fp = std::fopen(path.c_str(), "r");
    ASSERT_NE(fp, nullptr);
    unsigned lineCount = 0;
    char buf[512];
    while (std::fgets(buf, sizeof(buf), fp) != nullptr) {
        ++lineCount;
    }
    std::fclose(fp);
    std::remove(path.c_str());
    EXPECT_EQ(lineCount, 21u);  // 헤더 1 + 샘플 20
}
