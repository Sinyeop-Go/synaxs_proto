#include <gtest/gtest.h>

#ifdef __cplusplus
extern "C" {
#endif

#include "DAL/encoder/encoder.h"
#include "DAL/drivers.h"
#include "mocks/mock_encoder.h"

#ifdef __cplusplus
}
#endif

class EncoderTest : public ::testing::Test {
protected:
    encoder_t encoder;
    const float PI_VAL = 3.141592653589793f;

    void SetUp() override {
        // 기본 17비트 싱글턴 인코더 설정
        // 17-bit -> PPR = 131072
        EncoderResult_t result = Encoder_Reset(&encoder);
        ASSERT_EQ(result, ENCODER_RESULT_OK);

        result = Encoder_ConfigureType(&encoder, ENCODER_TYPE_SINGLETURN);
        ASSERT_EQ(result, ENCODER_RESULT_OK);

        result = Encoder_ConfigureResolution(&encoder, 17, 0);
        ASSERT_EQ(result, ENCODER_RESULT_OK);

        result = Encoder_ConfigureFilter(&encoder, 1.0f);
        ASSERT_EQ(result, ENCODER_RESULT_OK);

        result = Encoder_ConfigureLimits(&encoder, 200.0f);
        ASSERT_EQ(result, ENCODER_RESULT_OK);

        DRIVER_REGISTER(encoder, encoder_mock);
        fp_register_encoder(&encoder);

        // 하드웨어 드라이버 초기화 (init 함수 포인터 호출)
        if (encoder.init != nullptr) {
            result = encoder.init(&encoder);
            ASSERT_EQ(result, ENCODER_RESULT_OK);
        }
    }

    void TearDown() override {
        if (encoder.deinit != nullptr) {
            encoder.deinit(&encoder);
        }
        fp_unregister_encoder(&encoder);
    }
};

// 1. 스케일링 및 정상 동작 테스트
TEST_F(EncoderTest, NormalScalingOperation) {
    // 17-bit 인코더: PPR = 131072
    EXPECT_EQ(encoder.pulsePerRev, 131072U);

    // 가상 펄스 주입
    Mock_Encoder_SetRawData(1000, 0);

    // 첫 번째 Update는 초기 상태 동기화
    EncoderResult_t result = Encoder_Update(&encoder, 0.001f); // 1ms
    EXPECT_EQ(result, ENCODER_RESULT_OK);
    EXPECT_EQ(encoder.actualPositionPulse, 1000);
    EXPECT_NEAR(encoder.actualPositionRad, 1000.0f * (2.0f * PI_VAL / 131072.0f), 1e-5);
    EXPECT_FLOAT_EQ(encoder.actualVelocityRadSec, 0.0f); // 첫 번째 update의 속도는 0

    // 두 번째 Update: 펄스 1000 -> 2000 (1ms 동안 1000펄스 이동)
    Mock_Encoder_SetRawData(2000, 0);
    result = Encoder_Update(&encoder, 0.001f);
    EXPECT_EQ(result, ENCODER_RESULT_OK);
    EXPECT_EQ(encoder.actualPositionPulse, 2000);

    // 속도 계산 검증: 1000 pulse / 0.001s = 1,000,000 pulse/s
    // Rad/s = 1,000,000 * 2 * PI / 131072 = 47.93689
    float expectedVel = (1000.0f * 2.0f * PI_VAL / 131072.0f) / 0.001f;
    EXPECT_NEAR(encoder.actualVelocityRadSec, expectedVel, 1e-2);
}

// 2. LPF 필터 동작 테스트
TEST_F(EncoderTest, FilteringOperation) {
    // 필터 알파 계수를 0.1로 재설정
    encoder.lpfAlpha = 0.1f;
    Mock_Encoder_SetRawData(0, 0);
    Encoder_Update(&encoder, 0.001f); // 초기 동기화

    // 속도가 발생하도록 급격한 펄스 변화 주입
    Mock_Encoder_SetRawData(1310, 0); // ~10 rad/s

    // 1회 업데이트 (10% 반영)
    Encoder_Update(&encoder, 0.001f);
    float step1Vel = encoder.actualVelocityRadSec;

    // 2회 업데이트: 동일한 속도를 내기 위해 펄스를 추가로 1310만큼 이동 (누적 2620)
    Mock_Encoder_SetRawData(2620, 0);
    Encoder_Update(&encoder, 0.001f);
    float step2Vel = encoder.actualVelocityRadSec;

    EXPECT_GT(step2Vel, step1Vel); // 속도가 점진적으로 필터 추종하며 커져야 함
}

// 3. 싱글턴 랩어라운드(Wrap-around) 보정 테스트 - 정방향
TEST_F(EncoderTest, SingleturnWrapAroundForward) {
    // 17-bit PPR = 131072. 랩어라운드 발생 시뮬레이션
    // 이전 위치: PPR - 1000 (130072)
    Mock_Encoder_SetRawData(130072, 0);
    Encoder_Update(&encoder, 0.001f); // 초기화

    // 새 위치: 1000 (경계를 넘어감. 실제 이동 펄스: +2000)
    Mock_Encoder_SetRawData(1000, 0);
    EncoderResult_t result = Encoder_Update(&encoder, 0.001f);
    EXPECT_EQ(result, ENCODER_RESULT_OK);

    // 누적 절대 펄스는 130072 + 2000 = 132072 이어야 함
    EXPECT_EQ(encoder.actualPositionPulse, 132072);
}

// 4. 싱글턴 랩어라운드(Wrap-around) 보정 테스트 - 역방향
TEST_F(EncoderTest, SingleturnWrapAroundReverse) {
    // 이전 위치: 1000
    Mock_Encoder_SetRawData(1000, 0);
    Encoder_Update(&encoder, 0.001f); // 초기화

    // 새 위치: PPR - 1000 (130072). 실제 이동 펄스: -2000
    Mock_Encoder_SetRawData(130072, 0);
    EncoderResult_t result = Encoder_Update(&encoder, 0.001f);
    EXPECT_EQ(result, ENCODER_RESULT_OK);

    // 누적 절대 펄스는 1000 - 2000 = -1000 이어야 함
    EXPECT_EQ(encoder.actualPositionPulse, -1000);
}

// 5. 멀티턴 모드 동작 테스트
TEST_F(EncoderTest, MultiturnMode) {
    // 멀티턴 타입으로 재초기화
    EncoderResult_t initRes = Encoder_Reset(&encoder);
    ASSERT_EQ(initRes, ENCODER_RESULT_OK);

    initRes = Encoder_ConfigureType(&encoder, ENCODER_TYPE_MULTITURN);
    ASSERT_EQ(initRes, ENCODER_RESULT_OK);

    initRes = Encoder_ConfigureResolution(&encoder, 17, 16);
    ASSERT_EQ(initRes, ENCODER_RESULT_OK);

    initRes = Encoder_ConfigureFilter(&encoder, 1.0f);
    ASSERT_EQ(initRes, ENCODER_RESULT_OK);

    initRes = Encoder_ConfigureLimits(&encoder, 200.0f);
    ASSERT_EQ(initRes, ENCODER_RESULT_OK);

    DRIVER_REGISTER(encoder, encoder_mock);
    fp_register_encoder(&encoder);

    if (encoder.init != nullptr) {
        initRes = encoder.init(&encoder);
        ASSERT_EQ(initRes, ENCODER_RESULT_OK);
    }

    // 멀티턴은 HW 누적 펄스를 직접 동기화하므로 랩어라운드 계산을 하지 않음
    Mock_Encoder_SetRawData(500000, 0);
    Encoder_Update(&encoder, 0.001f);
    EXPECT_EQ(encoder.actualPositionPulse, 500000);
    EXPECT_EQ(encoder.actualMultiTurnCount, 500000 / 131072);
}

// 6. 결합형(Combined) 모드 동작 테스트 (싱글턴 + 멀티턴 동시 입력)
TEST_F(EncoderTest, CombinedMode) {
    // 결합형 타입으로 재초기화
    EncoderResult_t initRes = Encoder_Reset(&encoder);
    ASSERT_EQ(initRes, ENCODER_RESULT_OK);

    initRes = Encoder_ConfigureType(&encoder, ENCODER_TYPE_COMBINED);
    ASSERT_EQ(initRes, ENCODER_RESULT_OK);

    initRes = Encoder_ConfigureResolution(&encoder, 17, 16);
    ASSERT_EQ(initRes, ENCODER_RESULT_OK);

    initRes = Encoder_ConfigureFilter(&encoder, 1.0f);
    ASSERT_EQ(initRes, ENCODER_RESULT_OK);

    initRes = Encoder_ConfigureLimits(&encoder, 200.0f);
    ASSERT_EQ(initRes, ENCODER_RESULT_OK);

    DRIVER_REGISTER(encoder, encoder_mock);
    fp_register_encoder(&encoder);

    if (encoder.init != nullptr) {
        initRes = encoder.init(&encoder);
        ASSERT_EQ(initRes, ENCODER_RESULT_OK);
    }

    // 멀티턴 회전수 5, 싱글턴 펄스 10000 주입
    Mock_Encoder_SetRawData(10000, 5);
    Encoder_Update(&encoder, 0.001f);

    // 절대 펄스: 5 * 131072 + 10000 = 665360
    EXPECT_EQ(encoder.actualPositionPulse, 665360);
    EXPECT_EQ(encoder.actualMultiTurnCount, 5);
}

// 7. 과속도 보호 로직 (OSP - Over-Speed Protection) 테스트
TEST_F(EncoderTest, OverSpeedProtection) {
    Mock_Encoder_SetRawData(0, 0);
    Encoder_Update(&encoder, 0.001f); // 초기 동기화

    // 과속도 기준: 200.0 rad/s
    // 1ms 동안 5000 펄스 급격 주입
    // 5000 pulse / 0.001s = 5,000,000 pulse/s
    // Rad/s = 5,000,000 * 2 * PI / 131072 = 239.68 rad/s (> 200.0)
    Mock_Encoder_SetRawData(5000, 0);
    EncoderResult_t result = Encoder_Update(&encoder, 0.001f);

    EXPECT_EQ(result, ENCODER_RESULT_OVERSPEED);
    EXPECT_EQ(Encoder_GetState(&encoder), ENCODER_RESULT_OVERSPEED);
}

// 8. 하드웨어 에러 상태 검증 테스트
TEST_F(EncoderTest, HardwareErrorHandling) {
    Mock_Encoder_SetHwError(ENCODER_RESULT_HW_ERR);
    EncoderResult_t result = Encoder_Update(&encoder, 0.001f);

    EXPECT_EQ(result, ENCODER_RESULT_HW_ERR);
    EXPECT_EQ(Encoder_GetState(&encoder), ENCODER_RESULT_HW_ERR);
}

// 9. 원점 복귀(Homing) 테스트
TEST_F(EncoderTest, HomingSetup) {
    Mock_Encoder_SetRawData(50000, 0);
    Encoder_Update(&encoder, 0.001f);
    EXPECT_NE(encoder.actualPositionRad, 0.0f);
    EXPECT_FALSE(encoder.isHomingComplete);

    // 임의의 라디안 위치로 원점 지정 (e.g. 0.0 rad)
    Encoder_SetHoming(&encoder, 0.0f);
    EXPECT_TRUE(encoder.isHomingComplete);
    EXPECT_EQ(encoder.actualPositionPulse, 0);
    EXPECT_FLOAT_EQ(encoder.actualPositionRad, 0.0f);

    // 다시 이동 후 갱신 정상 동작 검증
    Mock_Encoder_SetRawData(51000, 0); // 1000 펄스 정방향 이동
    Encoder_Update(&encoder, 0.001f);
    EXPECT_EQ(encoder.actualPositionPulse, 1000);
}

// 10. 안전 예외 처리 (널 가드) 테스트
TEST_F(EncoderTest, NullPointerAndInvalidParameters) {
    // 구조체 NULL 가드
    EXPECT_EQ(Encoder_Reset(nullptr), ENCODER_RESULT_INVALID_PARAM);
    EXPECT_EQ(Encoder_ConfigureType(nullptr, ENCODER_TYPE_SINGLETURN), ENCODER_RESULT_INVALID_PARAM);
    EXPECT_EQ(Encoder_ConfigureResolution(nullptr, 17, 0), ENCODER_RESULT_INVALID_PARAM);
    EXPECT_EQ(Encoder_ConfigureFilter(nullptr, 1.0f), ENCODER_RESULT_INVALID_PARAM);
    EXPECT_EQ(Encoder_ConfigureLimits(nullptr, 200.0f), ENCODER_RESULT_INVALID_PARAM);
    EXPECT_EQ(Encoder_Update(nullptr, 0.001f), ENCODER_RESULT_INVALID_PARAM);
    EXPECT_EQ(Encoder_GetState(nullptr), ENCODER_RESULT_INVALID_PARAM);

    // 비정상 비트수 가드 (e.g. 0비트 또는 32비트 초과)
    EXPECT_EQ(Encoder_ConfigureResolution(&encoder, 0, 0), ENCODER_RESULT_INVALID_PARAM);
    EXPECT_EQ(Encoder_ConfigureResolution(&encoder, 32, 0), ENCODER_RESULT_INVALID_PARAM);

    // 비정상 LPF 계수 및 과속도 설정값 가드
    EXPECT_EQ(Encoder_ConfigureFilter(&encoder, 1.5f), ENCODER_RESULT_INVALID_PARAM);
    EXPECT_EQ(Encoder_ConfigureFilter(&encoder, -0.1f), ENCODER_RESULT_INVALID_PARAM);
    EXPECT_EQ(Encoder_ConfigureLimits(&encoder, -10.0f), ENCODER_RESULT_INVALID_PARAM);

    // readRaw 미등록 HW 에러
    encoder.readRaw = nullptr;
    EXPECT_EQ(Encoder_Update(&encoder, 0.001f), ENCODER_RESULT_HW_ERR);
}
