/**
 * @file    imotorplant.hpp
 * @author  sinyeop-go (tigergo98@gmail.com)
 * @brief   교체 가능한 모터 물리 plant 인터페이스 (C++, 시뮬 전용)
 * @version 0.1
 * @date    2026-06-14
 * @copyright Copyright (c) 2026
 *
 * 모든 모터 모델(SPMSM/IPMSM/AFPM/BLDC)이 공유하는 고정 경계.
 * 드라이브는 이 인터페이스만 보므로 어떤 모터가 꽂혀도 드라이브 코드는 불변이다.
 * plant 내부에서 UVW↔dq 변환을 숨기고 UVW 상전압을 입력, UVW 상전류·각·속도를 출력한다.
 *
 * 단위/정밀도 정책: docs/Design/units.md (시뮬 전용 C++ 플랜트 → double 허용)
 */
#ifndef SINAXIS_PLANT_IMOTORPLANT_HPP
#define SINAXIS_PLANT_IMOTORPLANT_HPP

namespace plant {

/**
 * @brief 모터 물리 파라미터 (불변 설정값). 모두 SI 단위.
 */
struct MotorParams {
    double   resistanceOhm    = 0.0;  ///< 상저항 R [Ω]
    double   inductanceDhenry = 0.0;  ///< d축 인덕턴스 Ld [H]
    double   inductanceQhenry = 0.0;  ///< q축 인덕턴스 Lq [H] (SPMSM: =Ld)
    double   fluxWb           = 0.0;  ///< 영구자석 자속 λm [Wb]
    double   inertiaKgM2      = 0.0;  ///< 회전자 관성 J [kg·m²]
    double   frictionNms      = 0.0;  ///< 점성 마찰 B [N·m·s]
    unsigned polePairs        = 1;    ///< 극쌍수 P [-]
    double   gearRatio        = 1.0;  ///< 기어비 [-] (기구부 환산)
};

/**
 * @brief 드라이브 → plant : 인가 상전압.
 */
struct PlantInput {
    double phaseVoltageUvolt = 0.0;  ///< U상 전압 [V]
    double phaseVoltageVvolt = 0.0;  ///< V상 전압 [V]
    double phaseVoltageWvolt = 0.0;  ///< W상 전압 [V]
    double dcLinkVoltageVolt = 0.0;  ///< DC 링크 전압 [V] (옵션)
};

/**
 * @brief plant → 드라이브 : 센서 피드백.
 * @note  전기각은 포함하지 않는다. 드라이브가 θ_e = polePairs · mechAngleRad 로 유도한다.
 */
struct PlantOutput {
    double mechAngleRad       = 0.0;  ///< 기계각 θ_m [rad]
    double mechVelocityRadSec = 0.0;  ///< 기계 각속도 ω_m [rad/s]
    double phaseCurrentUamp   = 0.0;  ///< U상 전류 [A]
    double phaseCurrentVamp   = 0.0;  ///< V상 전류 [A]
    double phaseCurrentWamp   = 0.0;  ///< W상 전류 [A]
    double torqueNm           = 0.0;  ///< 전자기 토크 T [N·m] (옵션)
};

/**
 * @brief 교체 가능한 모터 plant 인터페이스 (고정 경계).
 */
class IMotorPlant {
public:
    virtual ~IMotorPlant() = default;

    /**
     * @brief 파라미터를 적용하고 내부 상태(각·속도·전류)를 0으로 초기화한다.
     */
    virtual void reset(const MotorParams& params) = 0;

    /**
     * @brief dtSec(초) 동안 한 스텝 적분 후 피드백을 반환한다.
     * @param input  인가 상전압(UVW) + DC 링크 전압
     * @param dtSec  적분 스텝 [s]
     * @return       기계각·각속도·상전류·토크
     */
    virtual PlantOutput step(const PlantInput& input, double dtSec) = 0;

    /**
     * @brief 외부 부하 토크를 설정한다 [N·m]. (기구부/중력 부하)
     */
    virtual void setLoadTorque(double loadTorqueNm) = 0;
};

}  // namespace plant

#endif  // SINAXIS_PLANT_IMOTORPLANT_HPP
