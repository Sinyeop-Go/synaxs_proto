#include <gtest/gtest.h>
#include <cmath>

#ifdef __cplusplus
extern "C" {
#endif

#include "Control/current/current_controller.h"
#include "Control/foc/foc.h"
#include "Control/pid/pid.h"

#ifdef __cplusplus
}
#endif

class CurrentControllerTest : public ::testing::Test {
protected:
    CurrentController controller;
    float gainKp;
    float gainKi;
    float samplingTimeSec;

    void SetUp() override {
        // 기본 게인 및 주기 세팅
        gainKp = 2.0f;
        gainKi = 200.0f;
        samplingTimeSec = 0.0001f; // 10kHz

        // 제어기 초기화
        CurrentController_Init(&controller, gainKp, gainKi, samplingTimeSec);
    }

    void TearDown() override {
        // 별도 해제 필요 없음
    }
};

// 1. 초기화 검증 테스트
TEST_F(CurrentControllerTest, InitializeCorrectly) {
    EXPECT_FLOAT_EQ(controller.samplingTimeSec, samplingTimeSec);
    EXPECT_FLOAT_EQ(controller.pidId.kp, gainKp);
    EXPECT_FLOAT_EQ(controller.pidId.ki, gainKi);
    EXPECT_FLOAT_EQ(controller.pidIq.kp, gainKp);
    EXPECT_FLOAT_EQ(controller.pidIq.ki, gainKi);
    
    // 초기 적분 누적 및 히스토리는 0이어야 함
    EXPECT_FLOAT_EQ(controller.pidId.integral, 0.0f);
    EXPECT_FLOAT_EQ(controller.pidIq.integral, 0.0f);
    EXPECT_FLOAT_EQ(controller.pidId.prev_error, 0.0f);
    EXPECT_FLOAT_EQ(controller.pidIq.prev_error, 0.0f);
}

// 2. 입력 방어 예외 테스트 (Zero Vdc 및 음수 Vdc 방지)
TEST_F(CurrentControllerTest, UnderZeroVdcDefense) {
    CurrentControllerInput input;
    input.targetIdAmp = 0.0f;
    input.targetIqAmp = 1.0f;
    input.actualCurrentUamp = 0.0f;
    input.actualCurrentVamp = 0.0f;
    input.actualCurrentWamp = 0.0f;
    input.rotorAngleRad = 1.0f;
    input.dcLinkVoltageVdc = 0.0f;
    
    // 1) Vdc가 0인 극단적인 경우
    SVPWM_t pwmOutZero = CurrentController_Update(&controller, &input);
    
    // 출력 듀티비는 안전하게 0(또는 하프듀티 0.5)으로 처리되거나 Zero Division 없이 정상 반환되어야 함
    EXPECT_TRUE(pwmOutZero.duty_u >= 0.0f && pwmOutZero.duty_u <= 1.0f);
    EXPECT_TRUE(pwmOutZero.duty_v >= 0.0f && pwmOutZero.duty_v <= 1.0f);
    EXPECT_TRUE(pwmOutZero.duty_w >= 0.0f && pwmOutZero.duty_w <= 1.0f);

    // 2) Vdc가 음수인 경우
    input.dcLinkVoltageVdc = -24.0f;
    SVPWM_t pwmOutMinus = CurrentController_Update(&controller, &input);
    EXPECT_TRUE(pwmOutMinus.duty_u >= 0.0f && pwmOutMinus.duty_u <= 1.0f);
    EXPECT_TRUE(pwmOutMinus.duty_v >= 0.0f && pwmOutMinus.duty_v <= 1.0f);
    EXPECT_TRUE(pwmOutMinus.duty_w >= 0.0f && pwmOutMinus.duty_w <= 1.0f);
}

// 3. 정상 제어 업데이트 테스트
TEST_F(CurrentControllerTest, NormalUpdateFlow) {
    CurrentControllerInput input;
    input.targetIdAmp = 0.0f;
    input.targetIqAmp = 2.0f; // 2A 지령
    input.actualCurrentUamp = 0.0f;
    input.actualCurrentVamp = 0.0f;
    input.actualCurrentWamp = 0.0f;
    input.rotorAngleRad = 0.5236f; // 전기각 30도 (pi/6)
    input.dcLinkVoltageVdc = 24.0f;

    // 업데이트 호출
    SVPWM_t pwmOut = CurrentController_Update(&controller, &input);

    // 듀티가 유효한 범위(0.0 ~ 1.0)에 있는지 확인
    EXPECT_GE(pwmOut.duty_u, 0.0f); EXPECT_LE(pwmOut.duty_u, 1.0f);
    EXPECT_GE(pwmOut.duty_v, 0.0f); EXPECT_LE(pwmOut.duty_v, 1.0f);
    EXPECT_GE(pwmOut.duty_w, 0.0f); EXPECT_LE(pwmOut.duty_w, 1.0f);
}

// 4. 전압 포화 및 Anti-windup 동작 테스트
TEST_F(CurrentControllerTest, VoltageSaturationAndAntiWindup) {
    CurrentControllerInput input;
    input.targetIdAmp = 0.0f;
    input.targetIqAmp = 1000.0f; // 극도로 큰 1000A 지령
    input.actualCurrentUamp = 0.0f;
    input.actualCurrentVamp = 0.0f;
    input.actualCurrentWamp = 0.0f;
    input.rotorAngleRad = 0.0f;
    input.dcLinkVoltageVdc = 24.0f;

    // 20회 반복 업데이트를 수행하여 I항의 폭주를 방치/방지하는지 검증
    for (int i = 0; i < 20; ++i) {
        CurrentController_Update(&controller, &input);
    }

    // 최대 전압 한계는 Vdc / sqrt(3)이어야 함 -> 24 / 1.73205 = 13.856V
    float maxExpectedLimit = input.dcLinkVoltageVdc / std::sqrt(3.0f);
    
    // PI 제어기의 output_limit이 동적으로 maxExpectedLimit 부근으로 설정되어 있어야 함
    EXPECT_NEAR(controller.pidId.output_limit, maxExpectedLimit, 0.01f);
    EXPECT_NEAR(controller.pidIq.output_limit, maxExpectedLimit, 0.01f);

    // 적분 누적 오차가 output_limit을 크게 초과하지 않고 바운딩(Anti-windup) 되는지 확인
    // GTest의 pid.c 구현상, 적분 한도는 output_limit과 오차 부호에 따라 억제되어야 함
    EXPECT_LE(std::abs(controller.pidIq.integral), maxExpectedLimit + 5.0f);
}

// 5. 널 포인터 방어 테스트
TEST_F(CurrentControllerTest, NullPointerHandling) {
    CurrentControllerInput input;
    input.targetIdAmp = 1.0f;
    input.targetIqAmp = 1.0f;
    input.actualCurrentUamp = 1.0f;
    input.actualCurrentVamp = 1.0f;
    input.actualCurrentWamp = 1.0f;
    input.rotorAngleRad = 1.0f;
    input.dcLinkVoltageVdc = 1.0f;
    
    // 구조체 포인터가 NULL인 경우 업데이트를 안전하게 건너뛰고 0 듀티 반환해야 함
    SVPWM_t pwmOut1 = CurrentController_Update(nullptr, &input);
    SVPWM_t pwmOut2 = CurrentController_Update(&controller, nullptr);

    EXPECT_FLOAT_EQ(pwmOut1.duty_u, 0.0f);
    EXPECT_FLOAT_EQ(pwmOut1.duty_v, 0.0f);
    EXPECT_FLOAT_EQ(pwmOut1.duty_w, 0.0f);

    EXPECT_FLOAT_EQ(pwmOut2.duty_u, 0.0f);
    EXPECT_FLOAT_EQ(pwmOut2.duty_v, 0.0f);
    EXPECT_FLOAT_EQ(pwmOut2.duty_w, 0.0f);
}

