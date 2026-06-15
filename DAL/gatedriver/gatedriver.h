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
 * @brief 3상 PWM 듀티 명령 (정규화 0.0 ~ 1.0)
 *
 * 드라이브 코어의 SVPWM 출력을 출력단(GateDriver)으로 전달하기 위한 DAL 자체 타입.
 * Control 계층의 SVPWM_t 를 직접 참조하지 않아 DAL→Control 의존 역전을 방지한다.
 * (드라이브 루프 오케스트레이터가 SVPWM_t → PwmDuty_t 매핑을 수행한다.)
 */
typedef struct {
    float dutyU;                 // U상 듀티 [0.0 ~ 1.0]
    float dutyV;                 // V상 듀티 [0.0 ~ 1.0]
    float dutyW;                 // W상 듀티 [0.0 ~ 1.0]
} PwmDuty_t;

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
    // 4. 3상 PWM 듀티 출력 (시뮬=ROS publish, 실제=벤더 PWM HAL 타이머 CCR)
    //    PWM 펄스 생성/데드타임은 벤더 타이머가 담당하며, 본 seam 은 듀티 값 전달만 책임진다.
    GateDriverResult_t (*writeDuty)(struct GateDriverInterface* pInterface, PwmDuty_t duty);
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
 * @brief 3상 PWM 듀티 명령을 출력단으로 전달 (인버터 출력단 단일 추상화)
 *
 * Fault 래치 상태에서는 명령 듀티를 무시하고 0 듀티를 강제 출력한 뒤 FAULT 를 반환한다
 * (하드 안전: 래치된 고장 중 모터 구동 절대 금지). 물리적 Enable 인터록은 별개 경로
 * (GateDriver_Enable/Disable) 및 바인딩 구현/하드웨어가 담당한다.
 *
 * @param pInterface GateDriver 인스턴스 포인터
 * @param duty 3상 정규화 듀티 명령 (0.0 ~ 1.0)
 * @return GateDriverResult_t 동작 결과 (Fault 시 0 듀티 강제 후 FAULT 반환)
 */
GateDriverResult_t GateDriver_SetDuty(GateDriverInterface_t* pInterface, PwmDuty_t duty);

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
