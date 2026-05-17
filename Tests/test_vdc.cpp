#include <gtest/gtest.h>

#ifdef __cplusplus
extern "C" {
#endif

#include "DAL/vdc/vdc.h"
#include "DAL/drivers.h"
#include "mocks/mock_vdc.h"

#ifdef __cplusplus
}
#endif

class VdcTest : public ::testing::Test {
protected:
    VdcInterface_t vdc;

    void SetUp() override {
        // 기본 VDC 설정
        vdc.gain = 0.01f;                 // ADC 1당 0.01V
        vdc.offset = 0.0f;
        vdc.lpfAlpha = 1.0f;              // 초기값 세팅을 위해 첫 사이클은 LPF 없이 100% 반영
        vdc.limitMaxVoltage = 400.0f;     // OVP: 400V
        vdc.limitMinVoltage = 10.0f;      // UVP: 10V
        vdc.actualVoltage = 0.0f;
        vdc.state = VDC_RESULT_OK;
        vdc.pInstance = nullptr;
        vdc.readRaw = nullptr;

        DRIVER_REGISTER(vdc,vdc_mock);
        // Mock 등록
        fp_register_vdc(&vdc);
    }

    void TearDown() override {
        // Mock 해제
        fp_unregister_vdc(&vdc);
    }
};

// 1. 스케일링 및 정상 동작 테스트
TEST_F(VdcTest, NormalScalingOperation) {
    // ADC 값이 30000 이면: 30000 * 0.01 = 300.0V
    Mock_VDC_SetRawAdc(30000);

    VdcResult_t result = Vdc_Update(&vdc);

    EXPECT_EQ(result, VDC_RESULT_OK);
    EXPECT_EQ(Vdc_GetState(&vdc), VDC_RESULT_OK);
    EXPECT_FLOAT_EQ(Vdc_GetVoltage(&vdc), 300.0f);
}

// 2. LPF 필터 동작 테스트
TEST_F(VdcTest, FilteringOperation) {
    vdc.lpfAlpha = 0.1f; // 10% 씩 갱신
    vdc.actualVoltage = 200.0f; // 초기 전압

    // 입력값을 300.0V(30000)로 세팅
    Mock_VDC_SetRawAdc(30000);

    // 첫 업데이트: 200 + (300 - 200) * 0.1 = 210.0V
    Vdc_Update(&vdc);
    EXPECT_FLOAT_EQ(Vdc_GetVoltage(&vdc), 210.0f);

    // 두번째 업데이트: 210 + (300 - 210) * 0.1 = 219.0V
    Vdc_Update(&vdc);
    EXPECT_FLOAT_EQ(Vdc_GetVoltage(&vdc), 219.0f);
}

// 3. OVP 테스트
TEST_F(VdcTest, OverVoltageProtectionTrigger) {
    // OVP 기준: 400.0V. ADC 값을 45000(450.0V)로 세팅
    Mock_VDC_SetRawAdc(45000);

    VdcResult_t result = Vdc_Update(&vdc);

    EXPECT_EQ(result, VDC_RESULT_OVP);
    EXPECT_EQ(Vdc_GetState(&vdc), VDC_RESULT_OVP);
    EXPECT_FLOAT_EQ(Vdc_GetVoltage(&vdc), 450.0f);
}

// 4. UVP 테스트
TEST_F(VdcTest, UnderVoltageProtectionTrigger) {
    // UVP 기준: 10.0V. ADC 값을 500(5.0V)로 세팅
    Mock_VDC_SetRawAdc(500);

    VdcResult_t result = Vdc_Update(&vdc);

    EXPECT_EQ(result, VDC_RESULT_UVP);
    EXPECT_EQ(Vdc_GetState(&vdc), VDC_RESULT_UVP);
    EXPECT_FLOAT_EQ(Vdc_GetVoltage(&vdc), 5.0f);
}

// 5. 하드웨어 에러 발생 테스트
TEST_F(VdcTest, HardwareError) {
    Mock_VDC_SetHwError(VDC_RESULT_HW_ERR);

    VdcResult_t result = Vdc_Update(&vdc);

    EXPECT_EQ(result, VDC_RESULT_HW_ERR);
    EXPECT_EQ(Vdc_GetState(&vdc), VDC_RESULT_HW_ERR);
}

// 6. 널 포인터 파라미터 에러 핸들링
TEST_F(VdcTest, NullPointerHandling) {
    VdcResult_t result = Vdc_Update(nullptr);
    EXPECT_EQ(result, VDC_RESULT_INVALID_PARAM);

    EXPECT_EQ(Vdc_GetState(nullptr), VDC_RESULT_INVALID_PARAM);
    EXPECT_FLOAT_EQ(Vdc_GetVoltage(nullptr), 0.0f);
}
