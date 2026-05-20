/**
 * @file current.h
 * @author sinyeop-go (tigergo98@gmail.com)
 * @brief Current DAL (Device Abstraction Layer) Interface
 * @version 0.1
 * @date 2026-05-19
 *
 * @copyright Copyright (c) 2026
 *
 */
#ifndef DAL_CURRENT_CURRENT_H_
#define DAL_CURRENT_CURRENT_H_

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
 * @brief Calibration count defaults
 */
#define CURRENT_CALIBRATION_SAMPLES_DEFAULT    256

/**
 * @brief Current Result Enum
 */
typedef enum {
    CURRENT_RESULT_OK = 0,
    CURRENT_RESULT_NOT_CALIBRATED,
    CURRENT_RESULT_CALIBRATING,
    CURRENT_RESULT_HW_ERR,
    CURRENT_RESULT_OCP,
    CURRENT_RESULT_INVALID_PARAM
} CurrentResult_t;

/**
 * @brief Current Hardware Interface Structure
 */
typedef struct CurrentInterface {
    // 1. 설정 매개변수 (Configurations)
    float lpfAlpha;                      // LPF 필터 계수 (0.0 ~ 1.0)
    float limitMaxCurrent;               // 과전류 보호 임계값 [Ampere]
    float gainAmpsPerAdc;                // ADC -> Ampere 변환 게인
    uint16_t limitOcpDelayTicks;         // OCP 판정용 딜레이 틱 수
    bool isOcpLatch;                     // true: OCP 에러 래치(유지), false: 자동 복구

    // 2. 상태 변수 (States)
    float offsetAdc;                     // 측정된 ADC 제로 오프셋
    float actualCurrent;                 // 최종 필터링된 물리 전류 [Ampere]
    CurrentResult_t state;               // 현재 센서 상태
    bool isCalibrated;                   // 오프셋 교정 완료 여부
    bool isCalibrating;                  // 오프셋 교정 진행 여부

    // 3. 내부 상태용 (Internal Counters/Accumulators)
    uint32_t calibrationSampleCount;     // 교정에 필요한 총 샘플 수
    uint32_t calibrationSampleIndex;     // 현재 누적 샘플 인덱스
    uint64_t calibrationSum;             // 누적 Raw 값 합계
    uint16_t cntOcpTicks;                // OCP 카운터 틱 수

    // 4. 하드웨어 인스턴스 및 컨텍스트
    void* pInstance;                     // 하드웨어 인스턴스 (e.g. ADC_HandleTypeDef*)
    void* pConversionContext;            // 외부 변환 함수용 컨텍스트

    // 5. 함수 포인터 (Dependency Injection)
    CurrentResult_t (*readRaw)(struct CurrentInterface* pIntf, uint16_t* pRawValue);
    float (*convertRawToAmps)(uint16_t rawValue, float offset, float gain, void* pContext);
} CurrentInterface_t;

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
extern void (*fp_register_current)(CurrentInterface_t* pCurrentInterface);
extern void (*fp_unregister_current)(CurrentInterface_t* pCurrentInterface);

/*------------------------------------------------------------------------------
------
------    Global Functions
------
------------------------------------------------------------------------------*/
/**
 * @brief 매 제어 주기마다 호출하여 전류 값 갱신 및 OCP 판단
 * 
 * @param pIntf Current 인터페이스 포인터
 * @return CurrentResult_t 현재 상태 코드
 */
CurrentResult_t Current_Update(CurrentInterface_t* pIntf);

/**
 * @brief 오프셋 교정 프로세스 시작
 * 
 * @param pIntf Current 인터페이스 포인터
 * @param sampleCount 교정에 누적할 샘플 수 (0 이면 256 디폴트값 사용)
 * @return CurrentResult_t 교정 상태 (CURRENT_RESULT_CALIBRATING)
 */
CurrentResult_t Current_StartCalibration(CurrentInterface_t* pIntf, uint32_t sampleCount);

/**
 * @brief 오프셋 교정 진행 및 샘플 누적 (주기적 호출)
 * 
 * @param pIntf Current 인터페이스 포인터
 * @return CurrentResult_t 현재 진행 상태
 */
CurrentResult_t Current_UpdateCalibration(CurrentInterface_t* pIntf);

/**
 * @brief 필터링 완료된 최종 물리 전류 반환
 * 
 * @param pIntf Current 인터페이스 포인터
 * @return float 현재 전류 [Ampere]
 */
float Current_GetCurrent(const CurrentInterface_t* pIntf);

/**
 * @brief 현재 인터페이스의 센서 상태 반환
 * 
 * @param pIntf Current 인터페이스 포인터
 * @return CurrentResult_t 센서 상태 코드
 */
CurrentResult_t Current_GetState(const CurrentInterface_t* pIntf);

/**
 * @brief 센서 에러 상태(OCP)를 리셋하고 카운터 클리어
 * 
 * @param pIntf Current 인터페이스 포인터
 * @return CurrentResult_t 리셋 완료 후 상태 코드
 */
CurrentResult_t Current_ResetState(CurrentInterface_t* pIntf);

#ifdef __cplusplus
}
#endif

#endif /* DAL_CURRENT_CURRENT_H_ */
/**< end of file */
