#include <gtest/gtest.h>

#include <cmath>

#include "plant_transform.hpp"
#include "mechanical.hpp"
#include "pmsm_plant.hpp"

namespace {

// SPMSM 파라미터 (Ld=Lq)
plant::MotorParams makeSpmsmParams() {
    plant::MotorParams p;
    p.resistanceOhm    = 1.0;
    p.inductanceDhenry = 0.01;   // Ld
    p.inductanceQhenry = 0.01;   // Lq = Ld
    p.fluxWb           = 0.1;
    p.inertiaKgM2      = 0.001;  // J
    p.frictionNms      = 0.01;   // B
    p.polePairs        = 4;
    return p;
}

// 회전자각 피드백 기반 field-aligned 상전압: rotor q축에 v_q 인가 (v_d=0)
plant::PlantInput fieldAlignedVoltage(double vqVolt, double mechAngleRad, unsigned polePairs) {
    const double thetaElec = plant::electricalAngleRad(mechAngleRad, polePairs);
    const plant::AlphaBeta ab = plant::invPark(plant::Dq{0.0, vqVolt}, thetaElec);
    const plant::Uvw uvw = plant::invClarke(ab);
    plant::PlantInput in;
    in.phaseVoltageUvolt = uvw.u;
    in.phaseVoltageVvolt = uvw.v;
    in.phaseVoltageWvolt = uvw.w;
    in.dcLinkVoltageVolt = 24.0;
    return in;
}

// field-aligned 로 N틱 구동 후 최종 출력 반환
plant::PlantOutput driveFieldAligned(plant::PmsmPlant& plantModel, double vqVolt,
                                     double loadTorqueNm, unsigned steps, double dtSec,
                                     unsigned polePairs) {
    plantModel.setLoadTorque(loadTorqueNm);
    plant::PlantOutput out;
    double thetaM = 0.0;
    for (unsigned i = 0; i < steps; ++i) {
        const plant::PlantInput in = fieldAlignedVoltage(vqVolt, thetaM, polePairs);
        out = plantModel.step(in, dtSec);
        thetaM = out.mechAngleRad;
    }
    return out;
}

}  // namespace

// 1. reset 후 0 전압 → 정지 유지
TEST(PmsmPlantTest, ResetThenZeroInputStaysAtRest) {
    plant::PmsmPlant plantModel;
    plantModel.reset(makeSpmsmParams());

    plant::PlantOutput out;
    for (unsigned i = 0; i < 1000; ++i) {
        plant::PlantInput zero;  // 모든 전압 0
        out = plantModel.step(zero, 1e-4);
    }
    EXPECT_NEAR(out.mechAngleRad, 0.0, 1e-9);
    EXPECT_NEAR(out.mechVelocityRadSec, 0.0, 1e-9);
    EXPECT_NEAR(out.phaseCurrentUamp, 0.0, 1e-9);
    EXPECT_NEAR(out.torqueNm, 0.0, 1e-9);
}

// 2. IMotorPlant 인터페이스(다형)로 사용 가능
TEST(PmsmPlantTest, UsableThroughIMotorPlantInterface) {
    plant::PmsmPlant concrete;
    plant::IMotorPlant& iface = concrete;
    iface.reset(makeSpmsmParams());
    iface.setLoadTorque(0.0);
    plant::PlantInput in;
    in.phaseVoltageUvolt = 1.0;
    const plant::PlantOutput out = iface.step(in, 1e-4);
    EXPECT_TRUE(std::isfinite(out.mechVelocityRadSec));
    EXPECT_TRUE(std::isfinite(out.phaseCurrentUamp));
}

// 3. field-aligned v_q>0 → 회전자 가속 후 양의 정상상태
TEST(PmsmPlantTest, QAxisVoltageSpinsRotorUp) {
    const plant::MotorParams p = makeSpmsmParams();
    plant::PmsmPlant plantModel;
    plantModel.reset(p);

    const double dt = 1e-5;
    // 0.4s 시점 vs 0.5s 시점 비교(τ_mech=J/B=0.1s → 5τ에서 정착)
    const plant::PlantOutput at04 = driveFieldAligned(plantModel, 5.0, 0.0,
                                                      40000, dt, p.polePairs);
    const plant::PlantOutput at05 = driveFieldAligned(plantModel, 5.0, 0.0,
                                                      10000, dt, p.polePairs);
    EXPECT_GT(at05.mechVelocityRadSec, 0.0);              // 양의 방향 회전
    EXPECT_GT(at05.torqueNm, 0.0);                        // 양의 토크
    // 정착: 0.4s→0.5s 동안 속도 변화가 작음
    EXPECT_NEAR(at05.mechVelocityRadSec, at04.mechVelocityRadSec,
                0.05 * at05.mechVelocityRadSec);
}

// 4. v_q<0 → 역방향 회전 (부호 sanity)
TEST(PmsmPlantTest, ReverseQAxisVoltageReversesDirection) {
    const plant::MotorParams p = makeSpmsmParams();
    plant::PmsmPlant plantModel;
    plantModel.reset(p);
    const plant::PlantOutput out = driveFieldAligned(plantModel, -5.0, 0.0,
                                                     50000, 1e-5, p.polePairs);
    EXPECT_LT(out.mechVelocityRadSec, 0.0);
}

// 5. 부하 토크↑ → 정상상태 속도↓
TEST(PmsmPlantTest, HigherLoadGivesLowerSteadySpeed) {
    const plant::MotorParams p = makeSpmsmParams();

    plant::PmsmPlant noLoad;
    noLoad.reset(p);
    const plant::PlantOutput outNoLoad = driveFieldAligned(noLoad, 5.0, 0.0,
                                                           50000, 1e-5, p.polePairs);
    plant::PmsmPlant withLoad;
    withLoad.reset(p);
    const plant::PlantOutput outLoad = driveFieldAligned(withLoad, 5.0, 0.05,
                                                         50000, 1e-5, p.polePairs);

    EXPECT_GT(outNoLoad.mechVelocityRadSec, 0.0);
    EXPECT_LT(outLoad.mechVelocityRadSec, outNoLoad.mechVelocityRadSec);
}

// 6. SPMSM(Ld=Lq): 출력 토크는 릴럭턴스 항 없이 1.5P·λm·i_q 에 해당
//    (구동 후 토크와 q축 전류의 관계가 릴럭턴스 항 0과 일치하는지 — 토크 부호·존재 확인)
TEST(PmsmPlantTest, SpmsmProducesPositiveTorqueUnderQAxisDrive) {
    const plant::MotorParams p = makeSpmsmParams();
    plant::PmsmPlant plantModel;
    plantModel.reset(p);
    const plant::PlantOutput out = driveFieldAligned(plantModel, 5.0, 0.0,
                                                     2000, 1e-5, p.polePairs);
    // 가속 초기: q축 양전압 → 양의 토크. SPMSM이므로 토크는 λm·i_q 항이 지배.
    EXPECT_GT(out.torqueNm, 0.0);
}
