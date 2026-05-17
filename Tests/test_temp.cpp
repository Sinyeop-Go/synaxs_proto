#include <gtest/gtest.h>

#ifdef __cplusplus
extern "C" {
#endif

#include "DAL/temp/temp.h"
#include "DAL/drivers.h"
#include "mocks/mock_temp.h"

#ifdef __cplusplus
}
#endif

class TempTest : public ::testing::Test {
protected:
    TempInterface_t tempIntf;
    float mockGain;

    void SetUp() override {
        // 기본 Temp 설정
        tempIntf.lpfAlpha = 1.0f;              // 초기값 세팅을 위해 첫 사이클은 LPF 없이 100% 반영
        tempIntf.limitMaxTemp = 120.0f;        // OTP: 120 C
        tempIntf.limitMinTemp = -20.0f;        // UTP: -20 C
        tempIntf.actualTemperature = 0.0f;
        tempIntf.state = TEMP_RESULT_OK;
        tempIntf.pInstance = nullptr;

        // Mock 변환 컨텍스트 (Gain = 0.1)
        mockGain = 0.1f;
        tempIntf.pConversionContext = &mockGain;
        tempIntf.convertRawToTemp = Mock_Temp_LinearConvert;
        tempIntf.readRaw = nullptr;
        DRIVER_REGISTER(temp,temp_mock);
        // Mock 등록
        fp_register_temp(&tempIntf);
    }

    void TearDown() override {
        // Mock 해제
        fp_unregister_temp(&tempIntf);
    }
};

// 1. 사용자 정의 변환 함수 및 스케일링 정상 동작 테스트
TEST_F(TempTest, CustomConversionAndScaling) {
    // ADC 값이 500 이고 Gain이 0.1 이면: 50.0 C
    Mock_Temp_SetRawAdc(500);

    TempResult_t result = Temp_Update(&tempIntf);

    EXPECT_EQ(result, TEMP_RESULT_OK);
    EXPECT_EQ(Temp_GetState(&tempIntf), TEMP_RESULT_OK);
    EXPECT_FLOAT_EQ(Temp_GetTemperature(&tempIntf), 50.0f);
}

// 2. LPF 필터 동작 테스트
TEST_F(TempTest, FilteringOperation) {
    tempIntf.lpfAlpha = 0.1f; // 10% 씩 갱신
    tempIntf.actualTemperature = 20.0f; // 초기 온도

    // 입력값을 70.0 C (Raw 700) 로 세팅
    Mock_Temp_SetRawAdc(700);

    // 첫 업데이트: 20 + (70 - 20) * 0.1 = 25.0 C
    Temp_Update(&tempIntf);
    EXPECT_FLOAT_EQ(Temp_GetTemperature(&tempIntf), 25.0f);

    // 두번째 업데이트: 25 + (70 - 25) * 0.1 = 29.5 C
    Temp_Update(&tempIntf);
    EXPECT_FLOAT_EQ(Temp_GetTemperature(&tempIntf), 29.5f);
}

// 3. OTP 테스트
TEST_F(TempTest, OverTemperatureProtectionTrigger) {
    // OTP 기준: 120.0 C. ADC 값을 1250(125.0 C)로 세팅
    Mock_Temp_SetRawAdc(1250);

    TempResult_t result = Temp_Update(&tempIntf);

    EXPECT_EQ(result, TEMP_RESULT_OTP);
    EXPECT_EQ(Temp_GetState(&tempIntf), TEMP_RESULT_OTP);
    EXPECT_FLOAT_EQ(Temp_GetTemperature(&tempIntf), 125.0f);
}

// 4. UTP 테스트
TEST_F(TempTest, UnderTemperatureProtectionTrigger) {
    // UTP 기준: -20.0 C.
    // Gain이 0.1일 때 -250이면 -25.0 C. (ADC Raw를 int16으로 캐스팅한다고 가정할 수 있으나, 보통 Raw는 uint16.
    // 임베디드 ADC의 경우 offset이 들어가서 0일 때 -50C 등일 수 있음.
    // Mock 변환 로직은 (float)rawValue * gain 이므로 -값을 만들 수 없음.
    // 따라서 Mock의 Gain을 이용해서 테스트하기 위해 Custom Convert 함수를 잠깐 넣음.

    auto customConvert = [](uint16_t raw, void* ctx) -> float {
        return (float)raw - 50.0f; // raw 10 이면 -40.0 C
    };
    tempIntf.convertRawToTemp = customConvert;

    // Raw를 20으로 주면 20 - 50 = -30.0 C
    Mock_Temp_SetRawAdc(20);

    TempResult_t result = Temp_Update(&tempIntf);

    EXPECT_EQ(result, TEMP_RESULT_UTP);
    EXPECT_EQ(Temp_GetState(&tempIntf), TEMP_RESULT_UTP);
    EXPECT_FLOAT_EQ(Temp_GetTemperature(&tempIntf), -30.0f);
}

// 5. 하드웨어 에러 발생 테스트
TEST_F(TempTest, HardwareError) {
    Mock_Temp_SetHwError(TEMP_RESULT_HW_ERR);

    TempResult_t result = Temp_Update(&tempIntf);

    EXPECT_EQ(result, TEMP_RESULT_HW_ERR);
    EXPECT_EQ(Temp_GetState(&tempIntf), TEMP_RESULT_HW_ERR);
}

// 6. 널 포인터 파라미터 및 변환 함수 누락 핸들링
TEST_F(TempTest, NullPointerHandling) {
    // 1) pTempInterface가 nullptr일 때
    TempResult_t result = Temp_Update(nullptr);
    EXPECT_EQ(result, TEMP_RESULT_INVALID_PARAM);

    EXPECT_EQ(Temp_GetState(nullptr), TEMP_RESULT_INVALID_PARAM);
    EXPECT_FLOAT_EQ(Temp_GetTemperature(nullptr), 0.0f);

    // 2) 변환 함수가 세팅되지 않았을 때
    tempIntf.convertRawToTemp = nullptr;
    result = Temp_Update(&tempIntf);
    EXPECT_EQ(result, TEMP_RESULT_INVALID_PARAM);
}
