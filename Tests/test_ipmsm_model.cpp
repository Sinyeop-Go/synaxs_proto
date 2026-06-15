#include <gtest/gtest.h>

#include <cmath>

#include "motor_presets.hpp"
#include "plant_transform.hpp"
#include "mechanical.hpp"
#include "pmsm_dq.hpp"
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
    in.dcLinkVoltageVolt = 24.0;
    return in;
}

}  // namespace

// 1. 프리셋 sanity: SPMSM Ld=Lq, IPMSM Ld≠Lq, 모두 양수
TEST(IpmsmModelTest, PresetsSanity) {
    const plant::MotorParams sp = plant::spmsmPreset();
    EXPECT_DOUBLE_EQ(sp.inductanceDhenry, sp.inductanceQhenry);  // Ld=Lq

    const plant::MotorParams ip = plant::ipmsmPreset();
    EXPECT_NE(ip.inductanceDhenry, ip.inductanceQhenry);          // Ld≠Lq
    EXPECT_GT(ip.inductanceDhenry, 0.0);
    EXPECT_GT(ip.inductanceQhenry, 0.0);
    EXPECT_GT(ip.fluxWb, 0.0);
    EXPECT_GT(ip.inertiaKgM2, 0.0);
}

// 2. 같은 PmsmPlant 코드가 IPMSM 파라미터로 동작(다형 계약): 가속
TEST(IpmsmModelTest, SamePlantCodeRunsIpmsm) {
    const plant::MotorParams ip = plant::ipmsmPreset();
    plant::PmsmPlant plantModel;
    plantModel.reset(ip);

    plant::PlantOutput out;
    double thetaM = 0.0;
    for (unsigned i = 0; i < 50000; ++i) {
        out = plantModel.step(fieldAlignedVoltage(5.0, thetaM, ip.polePairs), 1e-5);
        thetaM = out.mechAngleRad;
    }
    EXPECT_GT(out.mechVelocityRadSec, 0.0);  // 코드 변경 없이 IPMSM 가속
}

// 3. IPMSM 릴럭턴스 토크 활성: i_d≠0·i_q≠0 에서 릴럭턴스 항 ≠ 0
TEST(IpmsmModelTest, ReluctanceTorqueActiveForIpmsm) {
    const plant::MotorParams ip = plant::ipmsmPreset();
    const plant::PmsmDqState cur{2.0, 3.0};  // i_d=2, i_q=3 (둘 다 0 아님)

    const double torque = plant::pmsmTorqueNm(cur, ip);
    const double magnetTorque = 1.5 * ip.polePairs * ip.fluxWb * cur.iqAmp;          // λm 항만
    const double reluctance   = 1.5 * ip.polePairs *
        (ip.inductanceDhenry - ip.inductanceQhenry) * cur.idAmp * cur.iqAmp;          // 릴럭턴스 항

    EXPECT_NEAR(torque, magnetTorque + reluctance, 1e-12);  // 전체 = 자석 + 릴럭턴스
    EXPECT_NE(reluctance, 0.0);                              // IPMSM 릴럭턴스 살아있음
    EXPECT_NE(torque, magnetTorque);                         // 무돌극 값과 다름
}
