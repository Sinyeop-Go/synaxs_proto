/**
 * @file    sim_loop.hpp
 * @author  sinyeop-go (tigergo98@gmail.com)
 * @brief   고정 dt 틱 루프 + CSV 내보내기 (C++, 시뮬 전용)
 * @version 0.1
 * @date    2026-06-15
 * @copyright Copyright (c) 2026
 *
 * 모터 plant를 고정 적분 스텝 dtSec로 한 스텝씩 전진시키며 매 틱 스냅샷을
 * 메모리에 캡처한다(파일 I/O 없음 → 단위 테스트 용이). writeCsv는 캡처된
 * 스냅샷을 별도로 CSV 파일로 내보낸다(캡처와 내보내기 분리).
 * ROS 무의존, motor_plant 인터페이스에만 의존. 단위/정밀도: docs/Design/units.md.
 */
#ifndef SINAXIS_SIM_SIM_LOOP_HPP
#define SINAXIS_SIM_SIM_LOOP_HPP

/*------------------------------------------------------------------------------
------    Includes
------------------------------------------------------------------------------*/
#include <functional>
#include <string>
#include <vector>

#include "imotorplant.hpp"

namespace sim {

/*------------------------------------------------------------------------------
------    Defines and Types
------------------------------------------------------------------------------*/
/**
 * @brief 한 틱의 스냅샷 (그 순간 캡처).
 */
struct SimSample {
    double             tSec = 0.0;   ///< 경과 가상시간 [s]
    plant::PlantInput  input;        ///< 그 틱에 인가한 상전압
    plant::PlantOutput output;       ///< step 후 피드백(각·속도·전류·토크)
};

/**
 * @brief 입력 제공자: (스텝 인덱스, 가상시간, 직전 plant 출력) → 인가 상전압.
 * @note  prevOutput 으로 폐루프(피드백 제어)를 표현한다. 개루프 제공자는 무시하면 된다.
 *        첫 틱의 prevOutput 은 zero-init(정지 상태).
 */
using InputProvider = std::function<plant::PlantInput(unsigned stepIndex, double tSec,
                                                      const plant::PlantOutput& prevOutput)>;

/**
 * @brief 고정 dt 틱 루프 설정.
 */
struct SimConfig {
    unsigned stepCount = 0;     ///< 총 틱 수
    double   dtSec     = 0.0;   ///< 고정 적분 스텝 [s]
};

/*------------------------------------------------------------------------------
------    Global Functions
------------------------------------------------------------------------------*/
/**
 * @brief 고정 dt 틱 루프. 시작 시 plant.reset(params), 매 틱 input 주입→step→캡처.
 * @note  파일 I/O 없음. 무효 설정(stepCount==0 / dtSec<=0 / 빈 provider)이면 빈 vector.
 *
 * @param motorPlant    스텝을 적분할 모터 plant
 * @param params        plant 초기화 파라미터
 * @param config        틱 수 + 고정 dt
 * @param inputProvider 매 틱 인가 상전압 제공자
 * @return std::vector<SimSample> 매 틱 스냅샷
 */
std::vector<SimSample> runSimLoop(plant::IMotorPlant&       motorPlant,
                                  const plant::MotorParams& params,
                                  const SimConfig&          config,
                                  const InputProvider&      inputProvider);

/**
 * @brief 캡처된 스냅샷을 CSV로 내보낸다(헤더 1줄 + 샘플당 1줄).
 *
 * @param samples 캡처된 스냅샷 목록
 * @param path    출력 CSV 경로
 * @return bool   성공 true / 파일 열기 실패 false
 */
bool writeCsv(const std::vector<SimSample>& samples, const std::string& path);

}  // namespace sim

#endif  // SINAXIS_SIM_SIM_LOOP_HPP
/**< end of file */
