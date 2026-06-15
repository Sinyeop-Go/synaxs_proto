#include <gtest/gtest.h>

#include "motor_presets.hpp"
#include "plant_transform.hpp"
#include "mechanical.hpp"
#include "pmsm_plant.hpp"

namespace {

// 회전자각 피드백 field-aligned 상전압 (test 전용 voltage-mode)
plant::PlantInput fieldAlignedVoltage(double vqVolt, double mechAngleRad, unsigned polePairs) {
    const double thetaElec = plant::electricalAngleRad(mechAngleRad, polePairs);
    const plant::Uvw uvw = plant::invClarke(plant::invPark(plant::Dq{0.0, vqVolt}, thetaElec));
    plant::PlantInput in;
    in.phaseVoltageUvolt = uvw.u;
    in.phaseVoltageVvolt = uvw.v;
    in.phaseVoltageWvolt = uvw.w;
    in.dcLinkVoltageVolt = 48.0;
    return in;
}

}  // namespace

// 1. AFPM 프리셋 sanity: 값 양수, SPMSM과 구별
TEST(AfpmModelTest, AfpmPresetSanity) {
    const plant::MotorParams a = plant::afpmPreset();
    EXPECT_GT(a.resistanceOhm, 0.0);
    EXPECT_GT(a.inductanceDhenry, 0.0);
    EXPECT_GT(a.inductanceQhenry, 0.0);
    EXPECT_GT(a.fluxWb, 0.0);
    EXPECT_GT(a.inertiaKgM2, 0.0);
    EXPECT_GE(a.polePairs, 1u);

    // SPMSM 프리셋과 구별되는 모터 (파라미터가 다름)
    const plant::MotorParams sp = plant::spmsmPreset();
    EXPECT_NE(a.polePairs, sp.polePairs);
}

// 2. 같은 PmsmPlant 코드가 AFPM 파라미터로 동작(다형 계약): 가속
TEST(AfpmModelTest, SamePlantCodeRunsAfpm) {
    const plant::MotorParams a = plant::afpmPreset();
    plant::PmsmPlant plantModel;
    plantModel.reset(a);

    plant::PlantOutput out;
    double thetaM = 0.0;
    for (unsigned i = 0; i < 50000; ++i) {
        out = plantModel.step(fieldAlignedVoltage(5.0, thetaM, a.polePairs), 1e-5);
        thetaM = out.mechAngleRad;
    }
    EXPECT_GT(out.mechVelocityRadSec, 0.0);  // 코드 변경 없이 AFPM 가속
}
