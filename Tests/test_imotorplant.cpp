/**
 * @file  test_imotorplant.cpp
 * @brief IMotorPlant 인터페이스 계약 테스트 (feat-imotorplant-iface)
 *
 * 물리 정확성이 아니라 "인터페이스가 구현 가능하고 다형적으로 사용 가능한가"를 검증한다.
 * 실제 물리 모델 검증은 feat-spmsm-model 에서 별도로 수행한다.
 */
#include "imotorplant.hpp"

#include <gtest/gtest.h>

#include <algorithm>
#include <memory>

using plant::IMotorPlant;
using plant::MotorParams;
using plant::PlantInput;
using plant::PlantOutput;

namespace {

/// 계약 검증용 최소 가짜 plant. q축 대신 U상 전압을 토크처럼 단순 적분(테스트 전용).
class FakePlant : public IMotorPlant {
public:
    void reset(const MotorParams& params) override {
        params_      = params;
        angleRad_    = 0.0;
        velRadSec_   = 0.0;
        loadNm_      = 0.0;
    }

    PlantOutput step(const PlantInput& input, double dtSec) override {
        const double torque = input.phaseVoltageUvolt - loadNm_;
        const double inertia = std::max(params_.inertiaKgM2, 1e-9);
        velRadSec_ += (torque / inertia) * dtSec;
        angleRad_  += velRadSec_ * dtSec;

        PlantOutput out;
        out.mechAngleRad       = angleRad_;
        out.mechVelocityRadSec = velRadSec_;
        out.torqueNm           = torque;
        return out;
    }

    void setLoadTorque(double loadTorqueNm) override { loadNm_ = loadTorqueNm; }

private:
    MotorParams params_{};
    double      angleRad_  = 0.0;
    double      velRadSec_ = 0.0;
    double      loadNm_    = 0.0;
};

}  // namespace

// 값 타입 기본값이 안전하게 0/단위값으로 초기화되는지
TEST(IMotorPlantContract, DefaultsAreZeroed) {
    MotorParams p;
    EXPECT_DOUBLE_EQ(p.resistanceOhm, 0.0);
    EXPECT_DOUBLE_EQ(p.fluxWb, 0.0);
    EXPECT_EQ(p.polePairs, 1u);
    EXPECT_DOUBLE_EQ(p.gearRatio, 1.0);

    PlantInput in;
    EXPECT_DOUBLE_EQ(in.phaseVoltageUvolt, 0.0);
    EXPECT_DOUBLE_EQ(in.dcLinkVoltageVolt, 0.0);

    PlantOutput out;
    EXPECT_DOUBLE_EQ(out.mechAngleRad, 0.0);
    EXPECT_DOUBLE_EQ(out.torqueNm, 0.0);
}

// 베이스 포인터를 통한 다형적 사용 (인터페이스 계약의 핵심)
TEST(IMotorPlantContract, PolymorphicUsageThroughBasePointer) {
    std::unique_ptr<IMotorPlant> motor = std::unique_ptr<FakePlant>(new FakePlant());
    MotorParams p;
    p.inertiaKgM2 = 0.001;
    motor->reset(p);

    PlantInput in;
    in.phaseVoltageUvolt = 1.0;  // 양의 토크
    PlantOutput out = motor->step(in, 0.001);

    EXPECT_GT(out.mechVelocityRadSec, 0.0);  // 가속
    EXPECT_DOUBLE_EQ(out.torqueNm, 1.0);
}

// reset 이 내부 상태를 0으로 되돌리는지
TEST(IMotorPlantContract, ResetClearsState) {
    FakePlant fp;
    MotorParams p;
    p.inertiaKgM2 = 0.001;
    fp.reset(p);

    PlantInput drive;
    drive.phaseVoltageUvolt = 1.0;
    fp.step(drive, 0.01);  // 상태를 흐트러뜨림

    fp.reset(p);
    PlantOutput out = fp.step(PlantInput{}, 0.001);  // 입력 0
    EXPECT_DOUBLE_EQ(out.mechAngleRad, 0.0);
    EXPECT_DOUBLE_EQ(out.mechVelocityRadSec, 0.0);
}

// 외부 부하 토크가 구동 토크를 상쇄하는지
TEST(IMotorPlantContract, SetLoadTorqueOpposesMotion) {
    FakePlant fp;
    MotorParams p;
    p.inertiaKgM2 = 0.001;
    fp.reset(p);
    fp.setLoadTorque(0.5);

    PlantInput in;
    in.phaseVoltageUvolt = 0.5;  // 순 토크 = 0.5 - 0.5 = 0
    PlantOutput out = fp.step(in, 0.001);
    EXPECT_NEAR(out.mechVelocityRadSec, 0.0, 1e-12);
}
