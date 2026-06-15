#include <gtest/gtest.h>

#ifdef __cplusplus
extern "C" {
#endif

#include "DAL/gatedriver/gatedriver.h"
#include "DAL/drivers.h"
#include "mocks/mock_gatedriver.h"

#ifdef __cplusplus
}
#endif

class GateDriverTest : public ::testing::Test {
protected:
    GateDriverInterface_t gdIntf;

    void SetUp() override {
        // 기본 설정 초기화
        gdIntf.isFaultActiveLow = true;   // Active Low Fault (0: Fault, 1: Normal)
        gdIntf.isEnableActiveLow = false; // Active High Enable (1: Enable, 0: Disable)
        gdIntf.isGateEnabled = false;     // 초기 상태는 Disable
        gdIntf.state = GATEDRIVER_RESULT_OK;
        gdIntf.pInstance = nullptr;
        gdIntf.readFault = nullptr;
        gdIntf.writeGateEnable = nullptr;
        gdIntf.writeFaultReset = nullptr;
        gdIntf.writeDuty = nullptr;

        // Mock 드라이버 초기화 및 매핑 등록
        DRIVER_REGISTER(gatedriver, gatedriver_mock);
        fp_register_gatedriver(&gdIntf);

        // Mock 내부 전역 상태 초기화
        Mock_GateDriver_SetPhysicalFault(false);
        Mock_GateDriver_SetHwError(GATEDRIVER_RESULT_OK);
    }

    void TearDown() override {
        // Mock 등록 해제
        fp_unregister_gatedriver(&gdIntf);
    }
};

// 1. 초기 안전 상태 확인 테스트
TEST_F(GateDriverTest, InitializationSafety) {
    EXPECT_EQ(gdIntf.isGateEnabled, false);
    EXPECT_EQ(gdIntf.state, GATEDRIVER_RESULT_OK);
    EXPECT_EQ(GateDriver_GetState(&gdIntf), GATEDRIVER_RESULT_OK);
}

// 2. 정상 구동 중 Enable / Disable 테스트
TEST_F(GateDriverTest, EnableAndDisable) {
    // Enable 제어
    GateDriverResult_t result = GateDriver_Enable(&gdIntf);
    EXPECT_EQ(result, GATEDRIVER_RESULT_OK);
    EXPECT_EQ(gdIntf.isGateEnabled, true);
    EXPECT_EQ(Mock_GateDriver_GetPhysicalEnableState(), true);

    // Disable 제어
    result = GateDriver_Disable(&gdIntf);
    EXPECT_EQ(result, GATEDRIVER_RESULT_OK);
    EXPECT_EQ(gdIntf.isGateEnabled, false);
    EXPECT_EQ(Mock_GateDriver_GetPhysicalEnableState(), false);
}

// 3. 물리 Fault 발생 시 이중 차단 및 래치 확인 테스트
TEST_F(GateDriverTest, DoubleSafetyShutdown) {
    // 1) 정상 동작으로 기동
    EXPECT_EQ(GateDriver_Enable(&gdIntf), GATEDRIVER_RESULT_OK);
    EXPECT_EQ(gdIntf.isGateEnabled, true);

    // 2) 물리 Fault 발생 모의
    Mock_GateDriver_SetPhysicalFault(true);

    // 3) Update 호출로 보호 동작 트리거
    GateDriverResult_t result = GateDriver_Update(&gdIntf);
    
    // 이중 안전장치로 인해 FAULT 결과가 반환되고 Gate가 소프트웨어적으로도 차단되어야 함
    EXPECT_EQ(result, GATEDRIVER_RESULT_FAULT);
    EXPECT_EQ(gdIntf.state, GATEDRIVER_RESULT_FAULT);
    EXPECT_EQ(gdIntf.isGateEnabled, false);
    EXPECT_EQ(Mock_GateDriver_GetPhysicalEnableState(), false);

    // 4) 래치 상태 검증: 물리 Fault가 복구(InActive)되어도 상태가 풀리면 안 됨
    Mock_GateDriver_SetPhysicalFault(false);
    result = GateDriver_Update(&gdIntf);

    EXPECT_EQ(result, GATEDRIVER_RESULT_FAULT);
    EXPECT_EQ(gdIntf.state, GATEDRIVER_RESULT_FAULT);
    EXPECT_EQ(gdIntf.isGateEnabled, false);
}

// 4. 오류 래치 해제 및 리셋 물리 연동 테스트
TEST_F(GateDriverTest, FaultLatchAndClear) {
    // 1) Fault 발생 및 Latch 상태로 전이
    Mock_GateDriver_SetPhysicalFault(true);
    GateDriver_Update(&gdIntf);
    EXPECT_EQ(gdIntf.state, GATEDRIVER_RESULT_FAULT);

    // 2) 물리 Fault가 여전히 Active일 때 Clear를 시도하면 거부되어야 함
    GateDriverResult_t clearResult = GateDriver_ClearFault(&gdIntf);
    EXPECT_EQ(clearResult, GATEDRIVER_RESULT_FAULT);
    EXPECT_EQ(gdIntf.state, GATEDRIVER_RESULT_FAULT);
    EXPECT_EQ(Mock_GateDriver_GetResetCount(), 0u);

    // 3) 물리 Fault 해제 후 Clear 시도 -> 통과 및 리셋 물리 핀 제어 수행
    Mock_GateDriver_SetPhysicalFault(false);
    clearResult = GateDriver_ClearFault(&gdIntf);
    
    EXPECT_EQ(clearResult, GATEDRIVER_RESULT_OK);
    EXPECT_EQ(gdIntf.state, GATEDRIVER_RESULT_OK);
    EXPECT_EQ(Mock_GateDriver_GetResetCount(), 1u); // HW Reset 펄스 수행 횟수 증가 확인

    // 4) 복구 후 게이트는 자동으로 켜지지 않고 꺼져 있는 상태로 유지되어야 함 (안전 가이드라인)
    EXPECT_EQ(gdIntf.isGateEnabled, false);
}

// 5. PWM 듀티 출력 seam: 정상 상태에서 듀티가 바인딩 구현으로 전달되는지 검증
TEST_F(GateDriverTest, SetDutyForwardsWhenNotFault) {
    EXPECT_EQ(GateDriver_Enable(&gdIntf), GATEDRIVER_RESULT_OK);

    PwmDuty_t cmdDuty = {0.3f, 0.4f, 0.5f};
    GateDriverResult_t result = GateDriver_SetDuty(&gdIntf, cmdDuty);
    EXPECT_EQ(result, GATEDRIVER_RESULT_OK);

    PwmDuty_t lastDuty = Mock_GateDriver_GetLastDuty();
    EXPECT_FLOAT_EQ(lastDuty.dutyU, 0.3f);
    EXPECT_FLOAT_EQ(lastDuty.dutyV, 0.4f);
    EXPECT_FLOAT_EQ(lastDuty.dutyW, 0.5f);
}

// 6. PWM 듀티 출력 seam: Fault 래치 상태에서는 0 듀티 강제 + FAULT 반환 (하드 안전)
TEST_F(GateDriverTest, SetDutyForcesZeroOnFault) {
    EXPECT_EQ(GateDriver_Enable(&gdIntf), GATEDRIVER_RESULT_OK);

    // 물리 Fault 발생 → Update 로 래치
    Mock_GateDriver_SetPhysicalFault(true);
    EXPECT_EQ(GateDriver_Update(&gdIntf), GATEDRIVER_RESULT_FAULT);

    // Fault 상태에서 비-0 듀티 명령을 내려도 0 듀티로 강제되어야 함
    PwmDuty_t cmdDuty = {0.3f, 0.4f, 0.5f};
    GateDriverResult_t result = GateDriver_SetDuty(&gdIntf, cmdDuty);
    EXPECT_EQ(result, GATEDRIVER_RESULT_FAULT);

    PwmDuty_t lastDuty = Mock_GateDriver_GetLastDuty();
    EXPECT_FLOAT_EQ(lastDuty.dutyU, 0.0f);
    EXPECT_FLOAT_EQ(lastDuty.dutyV, 0.0f);
    EXPECT_FLOAT_EQ(lastDuty.dutyW, 0.0f);
}

// 7. PWM 듀티 출력 seam: NULL 인스턴스/함수 포인터 부재 방어
TEST_F(GateDriverTest, SetDutyNullHandling) {
    PwmDuty_t cmdDuty = {0.1f, 0.1f, 0.1f};

    // 1) 인스턴스가 nullptr 일 때
    EXPECT_EQ(GateDriver_SetDuty(nullptr, cmdDuty), GATEDRIVER_RESULT_INVALID_PARAM);

    // 2) writeDuty 함수 포인터가 nullptr 일 때
    gdIntf.writeDuty = nullptr;
    EXPECT_EQ(GateDriver_SetDuty(&gdIntf, cmdDuty), GATEDRIVER_RESULT_INVALID_PARAM);
}

// 8. 널 포인터 및 함수 포인터 부재 예외 처리 테스트
TEST_F(GateDriverTest, NullParameterHandling) {
    // 1) 인스턴스가 nullptr일 때
    GateDriverResult_t result = GateDriver_Update(nullptr);
    EXPECT_EQ(result, GATEDRIVER_RESULT_INVALID_PARAM);
    EXPECT_EQ(GateDriver_Enable(nullptr), GATEDRIVER_RESULT_INVALID_PARAM);
    EXPECT_EQ(GateDriver_Disable(nullptr), GATEDRIVER_RESULT_INVALID_PARAM);
    EXPECT_EQ(GateDriver_ClearFault(nullptr), GATEDRIVER_RESULT_INVALID_PARAM);
    EXPECT_EQ(GateDriver_GetState(nullptr), GATEDRIVER_RESULT_INVALID_PARAM);

    // 2) readFault 함수 포인터가 nullptr 일 때 (즉시 Gate 차단 및 INVALID_PARAM 반환)
    gdIntf.isGateEnabled = true;
    gdIntf.readFault = nullptr;
    result = GateDriver_Update(&gdIntf);
    
    EXPECT_EQ(result, GATEDRIVER_RESULT_INVALID_PARAM);
    EXPECT_EQ(gdIntf.isGateEnabled, false); // 안전 차단 강제
    EXPECT_EQ(Mock_GateDriver_GetPhysicalEnableState(), false);
}
