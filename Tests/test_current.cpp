#include <gtest/gtest.h>

#ifdef __cplusplus
extern "C" {
#endif

#include "DAL/current/current.h"
#include "DAL/drivers.h"
#include "mocks/mock_current.h"

#ifdef __cplusplus
}
#endif

class CurrentTest : public ::testing::Test {
protected:
    CurrentInterface_t currentIntf;

    void SetUp() override {
        // 기본 인터페이스 설정 초기화
        currentIntf.lpfAlpha = 1.0f;               // 기본 LPF 없음 (1.0)
        currentIntf.limitMaxCurrent = 10.0f;       // OCP 한계: 10.0 A
        currentIntf.gainAmpsPerAdc = 0.01f;        // 1 ADC = 0.01 A
        currentIntf.limitOcpDelayTicks = 3;        // OCP 지연: 3 틱 지속되어야 함
        currentIntf.isOcpLatch = true;             // 기본 OCP 래치 모드 사용

        currentIntf.offsetAdc = 0.0f;
        currentIntf.actualCurrent = 0.0f;
        currentIntf.state = CURRENT_RESULT_NOT_CALIBRATED;
        currentIntf.isCalibrated = false;
        currentIntf.isCalibrating = false;
        currentIntf.calibrationSampleCount = 0;
        currentIntf.calibrationSampleIndex = 0;
        currentIntf.calibrationSum = 0;
        currentIntf.cntOcpTicks = 0;

        currentIntf.pInstance = nullptr;
        currentIntf.pConversionContext = nullptr;
        currentIntf.convertRawToAmps = Mock_Current_LinearConvert;
        currentIntf.readRaw = nullptr;

        // Mock 등록
        DRIVER_REGISTER(current, current_mock);
        fp_register_current(&currentIntf);
    }

    void TearDown() override {
        fp_unregister_current(&currentIntf);
    }
};

// 1. 오프셋 교정 (Calibration) - 런타임 동적 샘플 지정 및 0 입력 시 기본 매크로 256 검증
TEST_F(CurrentTest, OffsetCalibration_DynamicSamplesAndDefault) {
    // 1-1) 100개 샘플 동적 지정 테스트
    Mock_Current_SetRawAdc(0, 2048); // 제로 전류일 때 2048 ADC 유입으로 가정
    CurrentResult_t res = Current_StartCalibration(&currentIntf, 100);
    EXPECT_EQ(res, CURRENT_RESULT_CALIBRATING);
    EXPECT_EQ(currentIntf.state, CURRENT_RESULT_CALIBRATING);
    EXPECT_TRUE(currentIntf.isCalibrating);
    EXPECT_FALSE(currentIntf.isCalibrated);

    // 99개 샘플 누적 진행
    for (int i = 0; i < 99; ++i) {
        CurrentResult_t updateRes = Current_UpdateCalibration(&currentIntf);
        EXPECT_EQ(updateRes, CURRENT_RESULT_CALIBRATING);
    }

    // 100번째 샘플 누적 완료
    CurrentResult_t finalRes = Current_UpdateCalibration(&currentIntf);
    EXPECT_EQ(finalRes, CURRENT_RESULT_OK);
    EXPECT_EQ(currentIntf.state, CURRENT_RESULT_OK);
    EXPECT_FALSE(currentIntf.isCalibrating);
    EXPECT_TRUE(currentIntf.isCalibrated);
    EXPECT_FLOAT_EQ(currentIntf.offsetAdc, 2048.0f);

    // 1-2) 0 입력 시 기본값 256 틱 누적 검증
    currentIntf.isCalibrated = false;
    res = Current_StartCalibration(&currentIntf, 0);
    EXPECT_EQ(res, CURRENT_RESULT_CALIBRATING);
    EXPECT_EQ(currentIntf.calibrationSampleCount, 256);

    for (int i = 0; i < 255; ++i) {
        Current_UpdateCalibration(&currentIntf);
    }
    finalRes = Current_UpdateCalibration(&currentIntf);
    EXPECT_EQ(finalRes, CURRENT_RESULT_OK);
    EXPECT_TRUE(currentIntf.isCalibrated);
}

// 2. 오프셋 교정 중 하드웨어 에러 발생 시 처리 검증
TEST_F(CurrentTest, OffsetCalibration_HwErrorHandling) {
    Current_StartCalibration(&currentIntf, 10);

    // 5번 정상 수집
    for (int i = 0; i < 5; ++i) {
        Current_UpdateCalibration(&currentIntf);
    }

    // 하드웨어 에러 강제 주입
    Mock_Current_SetHwError(CURRENT_RESULT_HW_ERR);
    CurrentResult_t res = Current_UpdateCalibration(&currentIntf);
    EXPECT_EQ(res, CURRENT_RESULT_HW_ERR);
    EXPECT_EQ(currentIntf.state, CURRENT_RESULT_HW_ERR);
    EXPECT_FALSE(currentIntf.isCalibrating);
    EXPECT_FALSE(currentIntf.isCalibrated);
}

// 3. 물리 스케일링 변환 및 LPF 필터링 검증
TEST_F(CurrentTest, ScalingAndLpfFiltering) {
    // 캘리브레이션 수동 완료 설정 (오프셋 2000 ADC)
    currentIntf.isCalibrated = true;
    currentIntf.offsetAdc = 2000.0f;
    currentIntf.state = CURRENT_RESULT_OK;

    // ADC 3000 입력 -> (3000 - 2000) * 0.01 = 10.0 A 목표
    // lpfAlpha = 0.5 설정
    currentIntf.lpfAlpha = 0.5f;
    currentIntf.actualCurrent = 0.0f;
    Mock_Current_SetRawAdc(0, 3000);

    // 1회 갱신: 0.0 + 0.5 * (10.0 - 0.0) = 5.0 A
    Current_Update(&currentIntf);
    EXPECT_FLOAT_EQ(Current_GetCurrent(&currentIntf), 5.0f);

    // 2회 갱신: 5.0 + 0.5 * (10.0 - 5.0) = 7.5 A
    Current_Update(&currentIntf);
    EXPECT_FLOAT_EQ(Current_GetCurrent(&currentIntf), 7.5f);
}

// 4. OCP Glitch Filter 및 Latch 모드 검증 (isOcpLatch == true)
TEST_F(CurrentTest, OcpGlitchFilterAndLatchMode) {
    // 캘리브레이션 완료 상태
    currentIntf.isCalibrated = true;
    currentIntf.offsetAdc = 2000.0f;
    currentIntf.state = CURRENT_RESULT_OK;
    currentIntf.limitOcpDelayTicks = 3; // 3틱 이상
    currentIntf.limitMaxCurrent = 10.0f;
    currentIntf.isOcpLatch = true;

    // ADC 4000 입력 -> (4000 - 2000) * 0.01 = 20.0 A (OCP 한계인 10A 초과)
    Mock_Current_SetRawAdc(0, 4000);

    // 1틱 초과: OCP 트리거되지 않음 (카운터 1)
    CurrentResult_t res = Current_Update(&currentIntf);
    EXPECT_EQ(res, CURRENT_RESULT_OK);
    EXPECT_EQ(currentIntf.cntOcpTicks, 1);

    // 중간에 다시 정상 수준 복귀 시 카운터 리셋 검증
    Mock_Current_SetRawAdc(0, 2500); // 5.0 A
    res = Current_Update(&currentIntf);
    EXPECT_EQ(res, CURRENT_RESULT_OK);
    EXPECT_EQ(currentIntf.cntOcpTicks, 0);

    // 다시 과전류 주입
    Mock_Current_SetRawAdc(0, 4000); // 20.0 A
    Current_Update(&currentIntf); // 1틱
    Current_Update(&currentIntf); // 2틱
    res = Current_Update(&currentIntf); // 3틱 -> OCP 감지!
    EXPECT_EQ(res, CURRENT_RESULT_OCP);
    EXPECT_EQ(currentIntf.state, CURRENT_RESULT_OCP);
    EXPECT_EQ(currentIntf.cntOcpTicks, 3);

    // 안전 범위로 돌아왔으나 OCP 래치 모드이므로 잠겨 있어야 함 (Latch)
    Mock_Current_SetRawAdc(0, 2000); // 0.0 A
    res = Current_Update(&currentIntf);
    EXPECT_EQ(res, CURRENT_RESULT_OCP);
    EXPECT_FLOAT_EQ(Current_GetCurrent(&currentIntf), 0.0f); // 값은 변환되나 에러 상태 유지

    // 명시적 리셋 호출로 해제 검증
    res = Current_ResetState(&currentIntf);
    EXPECT_EQ(res, CURRENT_RESULT_OK);
    EXPECT_EQ(currentIntf.state, CURRENT_RESULT_OK);
    EXPECT_EQ(currentIntf.cntOcpTicks, 0);
}

// 5. OCP 자동 복구 모드 검증 (isOcpLatch == false)
TEST_F(CurrentTest, OcpAutoRecoveryMode) {
    currentIntf.isCalibrated = true;
    currentIntf.offsetAdc = 2000.0f;
    currentIntf.state = CURRENT_RESULT_OK;
    currentIntf.limitOcpDelayTicks = 1; // 즉시
    currentIntf.limitMaxCurrent = 10.0f;
    currentIntf.isOcpLatch = false; // 자동 복구

    // OCP 트리거
    Mock_Current_SetRawAdc(0, 4000); // 20.0 A
    CurrentResult_t res = Current_Update(&currentIntf);
    EXPECT_EQ(res, CURRENT_RESULT_OCP);

    // 안전 범위로 돌아오면 자동으로 OK 복구
    Mock_Current_SetRawAdc(0, 2500); // 5.0 A
    res = Current_Update(&currentIntf);
    EXPECT_EQ(res, CURRENT_RESULT_OK);
    EXPECT_EQ(currentIntf.state, CURRENT_RESULT_OK);
}

// 6. 음의 방향 과전류 보호(OCP) 절댓값 판정 검증 (-OCP)
TEST_F(CurrentTest, OcpNegativeValueDetection) {
    currentIntf.isCalibrated = true;
    currentIntf.offsetAdc = 2000.0f;
    currentIntf.state = CURRENT_RESULT_OK;
    currentIntf.limitOcpDelayTicks = 1;
    currentIntf.limitMaxCurrent = 10.0f;
    currentIntf.isOcpLatch = true;

    // ADC 500 입력 -> (500 - 2000) * 0.01 = -15.0 A (절댓값 15A는 10A보다 큼)
    Mock_Current_SetRawAdc(0, 500);
    CurrentResult_t res = Current_Update(&currentIntf);
    EXPECT_EQ(res, CURRENT_RESULT_OCP);
}

// 7. 교정되지 않은 상태에서의 업데이트 차단 검증
TEST_F(CurrentTest, UncalibratedSafetyBlock) {
    currentIntf.isCalibrated = false;
    currentIntf.state = CURRENT_RESULT_NOT_CALIBRATED;

    CurrentResult_t res = Current_Update(&currentIntf);
    EXPECT_EQ(res, CURRENT_RESULT_NOT_CALIBRATED);
}

// 8. 널 포인터 및 매개변수 유효성 예외 처리
TEST_F(CurrentTest, NullPointerSafetyGuards) {
    // nullptr 체크
    EXPECT_EQ(Current_Update(nullptr), CURRENT_RESULT_INVALID_PARAM);
    EXPECT_EQ(Current_StartCalibration(nullptr, 100), CURRENT_RESULT_INVALID_PARAM);
    EXPECT_EQ(Current_UpdateCalibration(nullptr), CURRENT_RESULT_INVALID_PARAM);
    EXPECT_FLOAT_EQ(Current_GetCurrent(nullptr), 0.0f);
    EXPECT_EQ(Current_GetState(nullptr), CURRENT_RESULT_INVALID_PARAM);
    EXPECT_EQ(Current_ResetState(nullptr), CURRENT_RESULT_INVALID_PARAM);

    // readRaw 함수 포인터가 세팅되지 않았을 때
    currentIntf.readRaw = nullptr;
    currentIntf.isCalibrated = true;
    EXPECT_EQ(Current_Update(&currentIntf), CURRENT_RESULT_INVALID_PARAM);
}
