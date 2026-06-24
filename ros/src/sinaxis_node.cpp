/**
 * @file    sinaxis_node.cpp
 * @author  sinyeop-go (tigergo98@gmail.com)
 * @brief   ROS2 노드 — 실제 MCU 펌웨어와 "같은 구조"로 드라이브를 시뮬 구동
 * @version 0.2
 * @date    2026-06-18
 * @copyright Copyright (c) 2026
 *
 * MCU 펌웨어 흐름을 거울처럼 따른다:
 *   ① 드라이브 초기화 — 디바이스 드라이버(DAL) 등록 + 코어/스케줄러/제어루프 초기화
 *   ② 백그라운드 슈퍼루프(while(1)) — 통신/진단/퍼블리시
 *   ③ PWM 동기 ADC 변환완료(62.5μs) ISR — 센서 snap → 위치 → 속도 → 토크(전류) → PWM
 *
 * 시뮬에선 ①=SimBridge 생성(DriveApp_Init, 드라이버=mock), ②=ROS 타이머 콜백,
 * ③=lock-step 가상시간으로 한 콜백마다 가상 ADC-EOC 인터럽트를 N회 실행(SimBridge 가
 * ADC/모터 하드웨어 대역). 펌웨어(DriveApp)는 MCU와 동일, 드라이버 바인딩만 다르다.
 */
#include <chrono>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "rclcpp/rclcpp.hpp"
#include "sensor_msgs/msg/joint_state.hpp"
#include "std_msgs/msg/float64.hpp"
#include "std_msgs/msg/float64_multi_array.hpp"

#include "imotorplant.hpp"
#include "motor_presets.hpp"
#include "pmsm_plant.hpp"
#include "sim_bridge.hpp"

using namespace std::chrono_literals;

class SinaxisNode : public rclcpp::Node {
public:
    SinaxisNode()
        : rclcpp::Node("sinaxis_node"),
          params_(plant::spmsmPreset()),
          bridge_(2.0f, 200.0f, kTickSec_f, params_.polePairs, 24.0) {
        // ───────── ① 드라이브 초기화 (MCU: main 진입 직후) ─────────
        //   bridge_ 생성 = DriveApp_Init(드라이버=mock 등록 + 코어/스케줄러 init).
        //   이어서 제어 모드(루프 구성 + 지령)를 설정한다.
        mode_   = this->declare_parameter<std::string>("mode", "velocity");
        target_ = this->declare_parameter<double>("target", 20.0);
        plant_.reset(params_);

        // 구성(루프 PI 이득 + 훅 등록) → DS402 Modes of Operation(0x6060) → 지령 순서.
        //   1=Profile Position, 3=Profile Velocity, 4=Profile Torque.
        if (mode_ == "current") {           // 토크(전류) 모드
            bridge_.setModeOfOperation(4);
            bridge_.setTargetCurrent(0.0f, static_cast<float>(target_));
        } else if (mode_ == "velocity") {   // 속도 모드 (속도→토크 캐스케이드)
            bridge_.configureSpeedLoop(0.05f, 5.0f, 5.0f);
            bridge_.setModeOfOperation(3);
            bridge_.setTargetVelocity(target_);
        } else if (mode_ == "position") {   // 위치 모드 (위치→속도→토크 캐스케이드)
            bridge_.configureSpeedLoop(0.05f, 5.0f, 5.0f);
            bridge_.configurePositionLoop(20.0f, 0.0f, 50.0f);
            bridge_.setModeOfOperation(1);
            bridge_.setTargetPosition(target_);
        } else {
            RCLCPP_WARN(get_logger(), "알 수 없는 mode '%s' → velocity", mode_.c_str());
            mode_ = "velocity";
            bridge_.configureSpeedLoop(0.05f, 5.0f, 5.0f);
            bridge_.setModeOfOperation(3);
            bridge_.setTargetVelocity(target_);
        }
        RCLCPP_INFO(get_logger(), "mode=%s target=%.3f", mode_.c_str(), target_);

        jointPub_ = create_publisher<sensor_msgs::msg::JointState>("joint_states", 10);
        statePub_ = create_publisher<std_msgs::msg::Float64MultiArray>("sinaxis/state", 10);
        // 그래프(rqt_plot/PlotJuggler)용 이름 붙은 스칼라 토픽 — 신호별로 깔끔히 선택.
        posPub_    = create_publisher<std_msgs::msg::Float64>("sinaxis/position", 10);
        velPub_    = create_publisher<std_msgs::msg::Float64>("sinaxis/velocity", 10);
        torquePub_ = create_publisher<std_msgs::msg::Float64>("sinaxis/torque", 10);
        iuPub_     = create_publisher<std_msgs::msg::Float64>("sinaxis/current_u", 10);
        ivPub_     = create_publisher<std_msgs::msg::Float64>("sinaxis/current_v", 10);
        iwPub_     = create_publisher<std_msgs::msg::Float64>("sinaxis/current_w", 10);
        // ② 백그라운드 슈퍼루프 = 20ms 주기 ROS 콜백(아래 onBackgroundTick)
        timer_ = create_wall_timer(20ms, std::bind(&SinaxisNode::onBackgroundTick, this));
    }

private:
    /** @brief ② 백그라운드 슈퍼루프 1스텝(MCU: while(1) 한 바퀴). */
    void onBackgroundTick() {
        // 백그라운드 작업(통신/진단/DS402). MCU: 필드버스 마스터 + DriveApp_BackgroundStep.
        //   여기선 노드가 미니 마스터로 DS402 시동 시퀀스를 발행해 Operation Enabled까지 진입.
        driveEnableSequencer();
        bridge_.backgroundStep();   // FSM 갱신 → 게이트 권한 결정(ISR 배치 전에)

        // ── ③ PWM 동기 ADC 변환완료 ISR: 20ms 동안 62.5μs 인터럽트 320회(lock-step 가상시간) ──
        for (unsigned k = 0; k < kIsrPerFrame_; ++k) {
            //  SimBridge = ADC/모터 하드웨어 대역:
            //   [ADC] plant 센서값 → mock 주입  →  DriveApp_OnAdcEoc(snap→위치→속도→토크→듀티)
            //   [인버터] 듀티 → 상전압 반환(게이트 OFF면 0=coast)
            const plant::PlantInput phaseVolt = bridge_(tick_, tick_ * kTickSec, last_);
            last_ = plant_.step(phaseVolt, kTickSec);   // 실제 MCU에선 진짜 모터가 이 적분을 대신함
            ++tick_;
        }

        publishState();
    }

    /** @brief DS402 마스터 모사: Statusword 보고 Controlword 발행(→ Operation Enabled 자동 진입). */
    void driveEnableSequencer() {
        const uint16_t sw = bridge_.getStatusword();
        uint16_t cw;
        if      (sw == 0x0008U) cw = 0x0080U;   // Fault            → Fault Reset
        else if (sw == 0x0040U) cw = 0x0006U;   // Switch On Disabled → Shutdown
        else if (sw == 0x0031U) cw = 0x0007U;   // Ready to Switch On → Switch On
        else if (sw == 0x0033U) cw = 0x000FU;   // Switched On        → Enable Operation
        else                    cw = 0x000FU;   // Operation Enabled  → 유지
        bridge_.setControlword(cw);
    }

    void publishState() {
        auto js = sensor_msgs::msg::JointState();
        js.header.stamp = now();
        js.name = {"rotor_joint"};
        js.position = {last_.mechAngleRad};
        js.velocity = {last_.mechVelocityRadSec};
        jointPub_->publish(js);

        auto st = std_msgs::msg::Float64MultiArray();
        st.data = {last_.mechAngleRad, last_.mechVelocityRadSec, last_.torqueNm,
                   last_.phaseCurrentUamp, last_.phaseCurrentVamp, last_.phaseCurrentWamp};
        statePub_->publish(st);

        auto pub1 = [](const rclcpp::Publisher<std_msgs::msg::Float64>::SharedPtr& p, double v) {
            std_msgs::msg::Float64 m;
            m.data = v;
            p->publish(m);
        };
        pub1(posPub_,    last_.mechAngleRad);        // 위치(엔코더) [rad]
        pub1(velPub_,    last_.mechVelocityRadSec);  // 속도 [rad/s]
        pub1(torquePub_, last_.torqueNm);            // 토크 [N·m]
        pub1(iuPub_,     last_.phaseCurrentUamp);    // U상 전류 [A]
        pub1(ivPub_,     last_.phaseCurrentVamp);    // V상 전류 [A]
        pub1(iwPub_,     last_.phaseCurrentWamp);    // W상 전류 [A]
    }

    static constexpr double kTickSec   = 62.5e-6;     // 16kHz ADC/전류 ISR 주기
    static constexpr float  kTickSec_f = 62.5e-6f;
    static constexpr unsigned kIsrPerFrame_ = 320;    // 20ms / 62.5μs

    plant::MotorParams  params_;
    plant::PmsmPlant    plant_;
    sim::SimBridge      bridge_;
    plant::PlantOutput  last_{};
    unsigned            tick_ = 0;
    std::string         mode_;
    double              target_ = 0.0;

    rclcpp::Publisher<sensor_msgs::msg::JointState>::SharedPtr jointPub_;
    rclcpp::Publisher<std_msgs::msg::Float64MultiArray>::SharedPtr statePub_;
    rclcpp::Publisher<std_msgs::msg::Float64>::SharedPtr posPub_, velPub_, torquePub_;
    rclcpp::Publisher<std_msgs::msg::Float64>::SharedPtr iuPub_, ivPub_, iwPub_;
    rclcpp::TimerBase::SharedPtr timer_;
};

int main(int argc, char** argv) {
    rclcpp::init(argc, argv);
    rclcpp::spin(std::make_shared<SinaxisNode>());
    rclcpp::shutdown();
    return 0;
}
