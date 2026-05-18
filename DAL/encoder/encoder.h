/**
 * @file encoder.h
 * @author sinyeop-go (tigergo98@gmail.com)
 * @brief Encoder Interface Device Abstraction Layer
 * @version 0.1
 * @date 2026-05-18
 *
 * @copyright Copyright (c) 2026
 *
 */
#ifndef ENCODER_H_
#define ENCODER_H_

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
 * @brief Encoder Result Enum
 */
typedef enum {
    ENCODER_RESULT_OK = 0,
    ENCODER_REGISTER_FAIL,
    ENCODER_RESULT_HW_ERR,
    ENCODER_RESULT_OVERSPEED,
    ENCODER_RESULT_SIGNAL,
    ENCODER_RESULT_INVALID_PARAM
} EncoderResult_t;

/**
 * @brief Encoder Type Enum
 */
typedef enum {
    ENCODER_TYPE_SINGLETURN = 0, // 싱글턴: 0 ~ PPR-1 사이에서 랩어라운드가 발생하여 SW 보정 연산 필요
    ENCODER_TYPE_MULTITURN,      // 멀티턴: 하드웨어나 절대치 센서 통신에서 자체적으로 누적 값을 제공
    ENCODER_TYPE_COMBINED        // 싱글턴+멀티턴 결합: 회전수(Multi-turn count)와 1회전 내 위치(Single-turn pulse)를 동시에 수신하여 절대 누적 펄스 직접 연산
} EncoderType_t;

/**
 * @brief Encoder Raw Data Structure
 */
typedef struct {
    int32_t rawPulse;       // 싱글턴 펄스 값 (또는 멀티턴 타입인 경우 누적 펄스 값)
    int32_t multiTurnCount; // 결합형 타입인 경우의 가상 회전수 [Turn]
} EncoderRawData_t;

/**
 * @brief Encoder Hardware Interface Structure (encoder_t)
 */
typedef struct EncoderInterface {
    // 설정 (Configurations)
    EncoderType_t type;          // 싱글턴 vs 멀티턴 vs 결합형 인코더 타입
    uint8_t singleTurnBits;      // 싱글턴 비트 수 (e.g., 17-bit -> PPR = 131072)
    uint8_t multiTurnBits;       // 멀티턴 비트 수 (e.g., 16-bit)
    uint32_t pulsePerRev;        // 한 회전당 엔코더 펄스 수 [Pulse] (1U << singleTurnBits)
    float lpfAlpha;              // 속도 필터링용 LPF 계수 (0.0 ~ 1.0)
    float limitMaxSpeedRadSec;   // 과속도(OSP) 임계값 [rad/s]

    // 상태 (States)
    int32_t actualPositionPulse; // 누적 절대 인코더 펄스 카운트 [Pulse]
    int32_t actualMultiTurnCount;// 누적 멀티턴 회전수 [Turn]
    float actualPositionRad;     // 라디안 위치 피드백 [rad]
    float actualVelocityRadSec;  // 필터링 완료된 최종 각속도 [rad/s]
    bool isHomingComplete;       // 원점 복귀 완료 상태 플래그
    EncoderResult_t state;       // 현재 모듈 오류 상태

    // 이전 상태 기록 (속도 추정 및 싱글턴 보정용)
    int32_t prevPositionPulse;   // 이전 주기 인코더 펄스 카운트 [Pulse]
    bool isFirstUpdate;          // 최초 구동시 이전 상태 초기화 가드 플래그

    // 하드웨어 인스턴스
    void* pInstance;             // QEI Timer/SPI Register 핸들러 포인터

    // 하드웨어 종속성 분리 함수 포인터 (자식 클래스에서 구현 및 바인딩)
    EncoderResult_t (*init)(struct EncoderInterface* pEncoderInterface);
    EncoderResult_t (*readRaw)(struct EncoderInterface* pEncoderInterface, EncoderRawData_t* pRawData);
    EncoderResult_t (*deinit)(struct EncoderInterface* pEncoderInterface);
} encoder_t;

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
// 인코더 드라이버 등록/해제용 전역 함수 포인터 (encoder.h 선언)
extern void (*fp_register_encoder)(encoder_t* pEncoderInterface);
extern void (*fp_unregister_encoder)(encoder_t* pEncoderInterface);

/*------------------------------------------------------------------------------
------
------    Global Functions
------
------------------------------------------------------------------------------*/
/**
 * @brief 인코더 기본 상태 초기화/리셋 (모든 상태 변수를 기본값으로 설정)
 *
 * @param pEncoderInterface 인코더 인스턴스 포인터
 * @return EncoderResult_t 결과 상태
 */
EncoderResult_t Encoder_Reset(encoder_t* pEncoderInterface);

/**
 * @brief 인코더 유형 설정
 *
 * @param pEncoderInterface 인코더 인스턴스 포인터
 * @param type 인코더 유형 (싱글턴, 멀티턴, 결합형)
 * @return EncoderResult_t 결과 상태
 */
EncoderResult_t Encoder_ConfigureType(encoder_t* pEncoderInterface, EncoderType_t type);

/**
 * @brief 인코더 분해능(비트수) 및 PPR 계산 설정
 *
 * @param pEncoderInterface 인코더 인스턴스 포인터
 * @param singleTurnBits 싱글턴 비트 수 (e.g. 17)
 * @param multiTurnBits 멀티턴 비트 수 (e.g. 16)
 * @return EncoderResult_t 결과 상태
 */
EncoderResult_t Encoder_ConfigureResolution(encoder_t* pEncoderInterface, uint8_t singleTurnBits, uint8_t multiTurnBits);

/**
 * @brief 속도 필터(LPF) 계수 설정
 *
 * @param pEncoderInterface 인코더 인스턴스 포인터
 * @param alpha LPF 계수 (0.0 ~ 1.0)
 * @return EncoderResult_t 결과 상태
 */
EncoderResult_t Encoder_ConfigureFilter(encoder_t* pEncoderInterface, float alpha);

/**
 * @brief 보호 동작(OSP) 속도 임계값 설정
 *
 * @param pEncoderInterface 인코더 인스턴스 포인터
 * @param limitMaxSpeedRadSec OSP 임계 속도 [rad/s]
 * @return EncoderResult_t 결과 상태
 */
EncoderResult_t Encoder_ConfigureLimits(encoder_t* pEncoderInterface, float limitMaxSpeedRadSec);

/**
 * @brief 주기적으로 인코더 펄스를 취득하여 다회전 위치/속도 연산 및 OSP 검출
 *
 * @param pEncoderInterface 인코더 인스턴스 포인터
 * @param ts 제어 주기 시간 (sampling time) [s]
 * @return EncoderResult_t 인코더의 에러/폴트 상태 리턴
 */
EncoderResult_t Encoder_Update(encoder_t* pEncoderInterface, float ts);

/**
 * @brief controller.c FOC 구동 루프에서 직접 호출하는 피드백 반환 API (규격 완벽 호환)
 *
 * @param pEncoderInterface 인코더 인스턴스 포인터
 * @param pPosRad 라디안 위치 피드백 [rad] 반환 포인터
 * @param pVelRadSec 필터링 완료된 최종 각속도 [rad/s] 반환 포인터
 */
void encoder_get_data(encoder_t* pEncoderInterface, float* pPosRad, float* pVelRadSec);

/**
 * @brief 현재 에러/폴트 상태 획득 API
 *
 * @param pEncoderInterface 인코더 인스턴스 포인터
 * @return EncoderResult_t 현재 에러/폴트 상태
 */
EncoderResult_t Encoder_GetState(const encoder_t* pEncoderInterface);

/**
 * @brief 수동 원점 지정 및 원점 복귀 상태 마킹 API
 *
 * @param pEncoderInterface 인코더 인스턴스 포인터
 * @param homingPositionRad 수동 원점으로 설정할 라디안 위치 [rad]
 */
void Encoder_SetHoming(encoder_t* pEncoderInterface, float homingPositionRad);

#ifdef __cplusplus
}
#endif

#endif /* ENCODER_H_ */
/**< end of file */
