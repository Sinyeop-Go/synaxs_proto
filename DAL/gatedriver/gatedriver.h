/**
 * @file gatedriver.h
 * @author sinyeop-go (tigergo98@gmail.com)
 * @brief GateDriver Module Driver Abstraction Layer
 * @version 0.1
 * @date 2026-05-19
 *
 * @copyright Copyright (c) 2026
 *
 */
#ifndef GATEDRIVER_H_
#define GATEDRIVER_H_

#ifdef __cplusplus
extern "C" {
#endif

/*------------------------------------------------------------------------------
------
------    Includes
------
------------------------------------------------------------------------------*/
#include <stdint.h>
#include <stdbool.h>

/*------------------------------------------------------------------------------
------
------    Defines and Types
------
------------------------------------------------------------------------------*/
/**
 * @brief GateDriver Result & State Enum
 */
typedef enum {
    GATEDRIVER_RESULT_OK = 0,
    GATEDRIVER_REGISTER_FAIL,
    GATEDRIVER_RESULT_HW_ERR,
    GATEDRIVER_RESULT_FAULT,           // 외부 Fault Pin 감지 (오류 래치 상태)
    GATEDRIVER_RESULT_TIMEOUT,
    GATEDRIVER_RESULT_INVALID_PARAM
} GateDriverResult_t;

/**
 * @brief GateDriver Hardware Interface Structure
 */
typedef struct GateDriverInterface {
    // 설정 (Configurations)
    bool isFaultActiveLow;       // Fault 핀의 Active 레벨 설정 (true: Active Low, false: Active High)
    bool isEnableActiveLow;      // Enable 핀의 Active 레벨 설정 (true: Active Low, false: Active High)

    // 상태 (States)
    bool isGateEnabled;          // 현재 Gate Enable 상태 여부 (true: Enabled, false: Disabled)
    GateDriverResult_t state;    // 현재 게이트드라이버 상태 (OK, FAULT, HW_ERR 등)

    // 하드웨어 인스턴스
    void* pInstance;             // MCU GPIO 포트/핀 정보 등 하드웨어 종속 인스턴스 핸들

    // 함수 포인터 (하드웨어 종속 제어 주입)
    // 1. 물리적 Fault 핀 상태 읽기
    GateDriverResult_t (*readFault)(struct GateDriverInterface* pInterface, bool* pFaultState);
    // 2. 물리적 Gate Enable/Disable 핀 제어
    GateDriverResult_t (*writeGateEnable)(struct GateDriverInterface* pInterface, bool enableState);
    // 3. 물리적 Fault 리셋 핀 제어 (RST 핀 펄스 출력 등)
    GateDriverResult_t (*writeFaultReset)(struct GateDriverInterface* pInterface);
} GateDriverInterface_t;

/*------------------------------------------------------------------------------
------
------    Private Functions
------
------------------------------------------------------------------------------*/

/*------------------------------------------------------------------------------
------
------    Private variables
------
------------------------------------------------------------------------------*/

/*------------------------------------------------------------------------------
------
------    Macro
------
------------------------------------------------------------------------------*/

/*------------------------------------------------------------------------------
------
------    Global variables(external)
------
------------------------------------------------------------------------------*/
extern void (*fp_register_gatedriver)(GateDriverInterface_t* pGateDriverInterface);
extern void (*fp_unregister_gatedriver)(GateDriverInterface_t* pGateDriverInterface);

/*------------------------------------------------------------------------------
------
------    Global Functions
------
------------------------------------------------------------------------------*/
/**
 * @brief 주기적인 Fault 모니터링 및 이중 소프트웨어 차단 로직 실행
 * 
 * @param pInterface GateDriver 인스턴스 포인터
 * @return GateDriverResult_t 현재 게이트드라이버의 상태 반환
 */
GateDriverResult_t GateDriver_Update(GateDriverInterface_t* pInterface);

/**
 * @brief Gate Driver 출력 활성화 (정상 구동 상태 진입)
 * 
 * @param pInterface GateDriver 인스턴스 포인터
 * @return GateDriverResult_t 동작 결과 (Fault 상태인 경우 거부됨)
 */
GateDriverResult_t GateDriver_Enable(GateDriverInterface_t* pInterface);

/**
 * @brief Gate Driver 출력 비활성화 (안전 정지 상태 진입)
 * 
 * @param pInterface GateDriver 인스턴스 포인터
 * @return GateDriverResult_t 동작 결과
 */
GateDriverResult_t GateDriver_Disable(GateDriverInterface_t* pInterface);

/**
 * @brief 래치된 Fault 상태 해제 및 물리 리셋 핀 제어
 * 
 * @param pInterface GateDriver 인스턴스 포인터
 * @return GateDriverResult_t 동작 결과 (물리 Fault가 해결되지 않은 경우 해제 실패)
 */
GateDriverResult_t GateDriver_ClearFault(GateDriverInterface_t* pInterface);

/**
 * @brief 현재 GateDriver의 에러/상태 반환
 * 
 * @param pInterface GateDriver 인스턴스 포인터
 * @return GateDriverResult_t 현재 상태 정보
 */
GateDriverResult_t GateDriver_GetState(const GateDriverInterface_t* pInterface);

#ifdef __cplusplus
}
#endif

#endif /* GATEDRIVER_H_ */
/**< end of file */
