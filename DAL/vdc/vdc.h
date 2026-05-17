/**
 * @file vdc.h
 * @author sinyeop-go (tigergo98@gmail.com)
 * @brief VDC (Voltage DC) Module Driver Abstraction Layer
 * @version 0.1
 * @date 2026-05-17
 *
 * @copyright Copyright (c) 2026
 *
 */
#ifndef VDC_H_
#define VDC_H_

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
 * @brief VDC Result Enum
 */
typedef enum {
    VDC_RESULT_OK = 0,
    VDC_REGISTER_FAIL,
    VDC_RESULT_HW_ERR,
    VDC_RESULT_OVP,
    VDC_RESULT_UVP,
    VDC_RESULT_TIMEOUT,
    VDC_RESULT_INVALID_PARAM
} VdcResult_t;

/**
 * @brief VDC Hardware Interface Structure
 */
typedef struct VdcInterface {
    // 설정 (Configurations)
    float gain;                 // ADC Raw -> Voltage 변환 게인
    float offset;               // ADC Raw -> Voltage 오프셋
    float lpfAlpha;             // LPF 필터 계수 (0.0 ~ 1.0)
    float limitMaxVoltage;      // OVP 임계값
    float limitMinVoltage;      // UVP 임계값

    // 상태 (States)
    float actualVoltage;        // 필터링 완료된 최종 전압 [V]
    VdcResult_t state;          // 현재 에러 상태 (OK, OVP, UVP 등)

    // 하드웨어 인스턴스
    void* pInstance;            // 하드웨어 종속 인스턴스 (e.g. ADC_HandleTypeDef*)

    // 함수 포인터로 하드웨어 종속성 분리 (Mock 또는 타겟 HW 구현부)
    VdcResult_t (*readRaw)(struct VdcInterface* pVdcInterface, uint16_t* pRawValue);
} VdcInterface_t;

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
// VDC 드라이버 등록/해제용 전역 함수 포인터 (Mock, HAL 연동)
extern void (*fp_register_vdc)(VdcInterface_t* pVdcInterface);
extern void (*fp_unregister_vdc)(VdcInterface_t* pVdcInterface);

/*------------------------------------------------------------------------------
------
------    Global Functions
------
------------------------------------------------------------------------------*/
/**
 * @brief 주기적으로 VDC 전압 갱신 및 보호 로직 검사
 * 
 * @param pVdcInterface VDC 인스턴스 포인터
 * @return VdcResult_t 현재 VDC의 상태 리턴 (OK, OVP, UVP 등)
 */
VdcResult_t Vdc_Update(VdcInterface_t* pVdcInterface);

/**
 * @brief 현재 전압 반환
 * 
 * @param pVdcInterface VDC 인스턴스 포인터
 * @return float 현재 전압 [V]
 */
float Vdc_GetVoltage(const VdcInterface_t* pVdcInterface);

/**
 * @brief 현재 에러/상태 반환
 * 
 * @param pVdcInterface VDC 인스턴스 포인터
 * @return VdcResult_t 에러/상태 정보
 */
VdcResult_t Vdc_GetState(const VdcInterface_t* pVdcInterface);

#ifdef __cplusplus
}
#endif

#endif /* VDC_H_ */
/**< end of file */
