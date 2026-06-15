/**
 * @file    dummy_plant.hpp
 * @author  sinyeop-go (tigergo98@gmail.com)
 * @brief   placeholder 모터 plant (C++, 시뮬 전용) — feat-spmsm-model 에서 교체
 * @version 0.1
 * @date    2026-06-15
 * @copyright Copyright (c) 2026
 *
 * 실제 PMSM dq 모델 부재 상태에서 시뮬 파이프라인(틱→캡처→CSV→플롯)을 구동하기
 * 위한 임시 IMotorPlant 구현. 1차 기계 동역학만 모사하며 전자기 토크는 U상 전압에
 * 비례한다고 가정한다(개루프 데모용, 실제 물리 아님). 상전류는 0.
 */
#ifndef SINAXIS_SIM_DUMMY_PLANT_HPP
#define SINAXIS_SIM_DUMMY_PLANT_HPP

/*------------------------------------------------------------------------------
------    Includes
------------------------------------------------------------------------------*/
#include "imotorplant.hpp"

namespace sim {

/*------------------------------------------------------------------------------
------    Defines and Types
------------------------------------------------------------------------------*/
/**
 * @brief placeholder 플랜트: J·dω/dt = T - B·ω - τ_load, dθ/dt = ω.
 */
class DummyPlant : public plant::IMotorPlant {
public:
    void reset(const plant::MotorParams& params) override {
        params_             = params;
        mechAngleRad_       = 0.0;
        mechVelocityRadSec_ = 0.0;
        loadTorqueNm_       = 0.0;
    }

    plant::PlantOutput step(const plant::PlantInput& input, double dtSec) override {
        // placeholder: 전자기 토크를 U상 전압에 비례한다고 가정(개루프 데모용)
        const double torqueNm = TORQUE_PER_VOLT * input.phaseVoltageUvolt;
        const double inertia  = (params_.inertiaKgM2 > 0.0) ? params_.inertiaKgM2 : 1.0;

        // J·dω/dt = T - B·ω - τ_load  (Forward Euler)
        const double angularAccelRadSec2 =
            (torqueNm - params_.frictionNms * mechVelocityRadSec_ - loadTorqueNm_) / inertia;
        mechVelocityRadSec_ += angularAccelRadSec2 * dtSec;
        mechAngleRad_       += mechVelocityRadSec_ * dtSec;

        plant::PlantOutput out;
        out.mechAngleRad       = mechAngleRad_;
        out.mechVelocityRadSec = mechVelocityRadSec_;
        out.torqueNm           = torqueNm;
        // 상전류는 placeholder 단계에서 0 (실제 dq 전류는 feat-pmsm-dq-core)
        return out;
    }

    void setLoadTorque(double loadTorqueNm) override {
        loadTorqueNm_ = loadTorqueNm;
    }

private:
    static constexpr double TORQUE_PER_VOLT = 0.1;  ///< placeholder 변환계수 [N·m/V]

    plant::MotorParams params_{};
    double mechAngleRad_       = 0.0;
    double mechVelocityRadSec_ = 0.0;
    double loadTorqueNm_       = 0.0;
};

}  // namespace sim

#endif  // SINAXIS_SIM_DUMMY_PLANT_HPP
/**< end of file */
