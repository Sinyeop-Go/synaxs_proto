/**
 * @file    pmsm_plant.hpp
 * @author  sinyeop-go (tigergo98@gmail.com)
 * @brief   PMSM plant — 변환·전기·기계 조립 IMotorPlant 구현 (C++ double, 시뮬 전용)
 * @version 0.1
 * @date    2026-06-15
 * @copyright Copyright (c) 2026
 *
 * 한 틱: 상전압 →clarke→park(θ_e)→ v_dq →pmsmDqStep→ i_dq+T →mechanicalStep→ ω_m,θ_m
 *        → i_dq →invPark(θ_e)→invClarke→ 상전류. 물리식은 plant_transform/pmsm_dq/mechanical
 *        재사용(본 클래스는 배선만). SPMSM=Ld=Lq 파라미터(릴럭턴스 토크 0). 단위: units.md.
 */
#ifndef SINAXIS_PLANT_PMSM_PLANT_HPP
#define SINAXIS_PLANT_PMSM_PLANT_HPP

/*------------------------------------------------------------------------------
------    Includes
------------------------------------------------------------------------------*/
#include "imotorplant.hpp"
#include "mechanical.hpp"
#include "pmsm_dq.hpp"

namespace plant {

/*------------------------------------------------------------------------------
------    Defines and Types
------------------------------------------------------------------------------*/
/**
 * @brief PMSM plant (IMotorPlant 구현). SPMSM/IPMSM/AFPM 공통 — MotorParams로 구분.
 */
class PmsmPlant : public IMotorPlant {
public:
    /** @brief 파라미터 적용 + 내부 상태(i_dq, θ_m, ω_m) 0 초기화. */
    void reset(const MotorParams& params) override;

    /** @brief 한 틱 적분: 상전압 입력 → 상전류·각·속도·토크 피드백. */
    PlantOutput step(const PlantInput& input, double dtSec) override;

    /** @brief 외부 부하 토크 설정 [N·m]. */
    void setLoadTorque(double loadTorqueNm) override;

private:
    MotorParams     params_{};
    PmsmDqState     currentDq_{};        ///< i_d, i_q [A]
    MechanicalState mech_{};             ///< θ_m, ω_m
    double          loadTorqueNm_ = 0.0; ///< 부하 토크 [N·m]
};

}  // namespace plant

#endif  // SINAXIS_PLANT_PMSM_PLANT_HPP
/**< end of file */
