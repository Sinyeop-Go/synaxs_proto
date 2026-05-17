/**
 * @file temp.h
 * @author sinyeop-go (tigergo98@gmail.com)
 * @brief Temperature DAL (Device Abstraction Layer) Interface
 * @version 0.1
 * @date 2026-05-17
 *
 * @copyright Copyright (c) 2026
 *
 */
#ifndef DAL_TEMP_TEMP_H_
#define DAL_TEMP_TEMP_H_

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
 * @brief Temperature Result Enum
 */
typedef enum {
    TEMP_RESULT_OK = 0,
    TEMP_REGISTER_FAIL,
    TEMP_RESULT_HW_ERR,
    TEMP_RESULT_OTP,             // Over-Temperature Protection
    TEMP_RESULT_UTP,             // Under-Temperature Protection
    TEMP_RESULT_TIMEOUT,
    TEMP_RESULT_INVALID_PARAM
} TempResult_t;

/**
 * @brief Temperature Hardware Interface Structure
 */
typedef struct TempInterface {
    // 설정 (Configurations)
    float lpfAlpha;              // LPF 필터 계수 (0.0 ~ 1.0)
    float limitMaxTemp;          // 과온 보호 (OTP) 임계값 [Celsius]
    float limitMinTemp;          // 저온 보호 (UTP) 임계값 [Celsius]

    // 상태 (States)
    float actualTemperature;     // 필터링 완료된 최종 온도 [Celsius]
    TempResult_t state;          // 현재 에러 상태 (OK, OTP, UTP 등)

    // 하드웨어 인스턴스 및 변환 컨텍스트
    void* pInstance;             // 하드웨어 종속 인스턴스 (e.g. ADC_HandleTypeDef*)
    void* pConversionContext;    // 변환 로직용 데이터 (e.g. LUT 포인터 등)

    // 함수 포인터 분리
    // 1. Raw ADC 읽기 (하드웨어 종속)
    TempResult_t (*readRaw)(struct TempInterface* pTempInterface, uint16_t* pRawValue);
    // 2. Raw 값 -> 온도(Celsius) 변환 로직 주입 (센서 특성 종속)
    float (*convertRawToTemp)(uint16_t rawValue, void* pContext);
} TempInterface_t;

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
// 드라이버 등록/해제용 전역 함수 포인터
extern void (*fp_register_temp)(TempInterface_t* pTempInterface);
extern void (*fp_unregister_temp)(TempInterface_t* pTempInterface);

/*------------------------------------------------------------------------------
------
------    Global Functions
------
------------------------------------------------------------------------------*/
/**
 * @brief 주기적으로 온도 갱신 및 보호 로직 검사
 * 
 * @param pTempInterface Temp 인스턴스 포인터
 * @return TempResult_t 현재 Temp의 상태 리턴 (OK, OTP, UTP 등)
 */
TempResult_t Temp_Update(TempInterface_t* pTempInterface);

/**
 * @brief 현재 온도 반환
 * 
 * @param pTempInterface Temp 인스턴스 포인터
 * @return float 현재 온도 [Celsius]
 */
float Temp_GetTemperature(const TempInterface_t* pTempInterface);

/**
 * @brief 현재 에러/상태 반환
 * 
 * @param pTempInterface Temp 인스턴스 포인터
 * @return TempResult_t 에러/상태 정보
 */
TempResult_t Temp_GetState(const TempInterface_t* pTempInterface);

#ifdef __cplusplus
}
#endif

#endif /* DAL_TEMP_TEMP_H_ */
/**< end of file */
