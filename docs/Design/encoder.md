# Encoder Interface DAL Design

## 1. 개요 (Overview)
본 설계 문서는 서보 드라이브 피드백 및 FOC 제어 루프 구동을 위한 인코더(Encoder) 모듈의 구조를 명세한다. NVM, VDC, TEMP 모듈과 통일된 아키텍처 사상을 유지하며, `encoder_t` (또는 `struct EncoderInterface`) 구조체와 전역 함수 포인터 `fp_register_encoder`를 활용하여 임베디드 타겟의 하드웨어 종속성을 완전히 분리한다. 카멜 케이스(`camelCase`) 명명 및 물리 단위 접미사(`Pulse`, `Rad`, `RadSec`) 규칙을 엄격히 적용한다.

## 2. 데이터 구조 설계 (Data Structures)

### 2.1 Encoder Result Enum
인코더 작동 상태 및 에러 유형을 규정하는 열거형을 정의한다.
```c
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
```

### 2.2 Encoder Type Enum
인코더 물리 속성을 규정하는 타입 열거형을 정의한다.
```c
/**
 * @brief Encoder Type Enum
 */
typedef enum {
    ENCODER_TYPE_SINGLETURN = 0, // 싱글턴: 0 ~ PPR-1 사이에서 랩어라운드가 발생하여 SW 보정 연산 필요
    ENCODER_TYPE_MULTITURN,      // 멀티턴: 하드웨어나 절대치 센서 통신에서 자체적으로 누적 값을 제공
    ENCODER_TYPE_COMBINED        // 싱글턴+멀티턴 결합: 회전수(Multi-turn count)와 1회전 내 위치(Single-turn pulse)를 동시에 수신하여 절대 누적 펄스 직접 연산
} EncoderType_t;
```

### 2.3 Encoder Raw Data Structure
하드웨어(또는 통신 드라이버)로부터 취득한 원시 인코더 데이터를 포괄하기 위한 데이터 구조체이다.
```c
/**
 * @brief Encoder Raw Data Structure
 */
typedef struct {
    int32_t rawPulse;       // 싱글턴 펄스 값 (또는 멀티턴 타입인 경우 누적 펄스 값)
    int32_t multiTurnCount; // 결합형 타입인 경우의 가상 회전수 [Turn]
} EncoderRawData_t;
```

### 2.4 Encoder Interface Structure
설정 변수, 제어 주기 데이터, 실시간 피드백 상태, 그리고 하드웨어 인터페이스 함수 포인터를 하나의 `encoder_t` 구조체 내에 통합 캡슐화한다. `controller.h`의 `encoder_t* p_encoder`와의 연동을 위해 별칭 `encoder_t`를 제공한다.
```c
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
```

## 3. 모듈 아키텍처 및 인터페이스 연동 (Architecture)

### 3.1 DAL 레이어 드라이버 연결
다른 DAL 레이어 모듈들과 같이 `DAL/drivers.h`를 통해 Mock 및 타겟 구동 레지스터를 연결할 수 있도록 전역 함수 포인터를 선언한다.
```c
// 인코더 드라이버 등록/해제용 전역 함수 포인터 (encoder.h 선언)
extern void (*fp_register_encoder)(encoder_t* pEncoderInterface);
extern void (*fp_unregister_encoder)(encoder_t* pEncoderInterface);
```

### 3.2 Encoder 공통 API
```c
// 인코더 구조체 리셋/기본값 초기화
EncoderResult_t Encoder_Reset(encoder_t* pEncoderInterface);

// 인코더 유형 설정
EncoderResult_t Encoder_ConfigureType(encoder_t* pEncoderInterface, EncoderType_t type);

// 인코더 비트수(분해능) 및 PPR 계산 설정
EncoderResult_t Encoder_ConfigureResolution(encoder_t* pEncoderInterface, uint8_t singleTurnBits, uint8_t multiTurnBits);

// 속도 필터(LPF) 계수 설정
EncoderResult_t Encoder_ConfigureFilter(encoder_t* pEncoderInterface, float alpha);

// 보호 동작(OSP) 임계 속도 설정
EncoderResult_t Encoder_ConfigureLimits(encoder_t* pEncoderInterface, float limitMaxSpeedRadSec);

// 주기적으로 인코더 펄스를 취득하여 다회전 위치/속도 연산 및 OSP 검출
EncoderResult_t Encoder_Update(encoder_t* pEncoderInterface, float ts);

// controller.c FOC 구동 루프에서 직접 호출하는 피드백 반환 API (규격 완벽 호환)
void encoder_get_data(encoder_t* pEncoderInterface, float* pPosRad, float* pVelRadSec);

// 현재 에러/폴트 상태 획득 API
EncoderResult_t Encoder_GetState(const encoder_t* pEncoderInterface);

// 수동 원점 지정 및 원점 복귀 상태 마킹 API
void Encoder_SetHoming(encoder_t* pEncoderInterface, float homingPositionRad);
```

## 4. 로직 흐름 (Sequence Diagram)

```mermaid
sequenceDiagram
    participant App as Control Loop (controller.c)
    participant ENC as Encoder_Update
    participant HW as Mock_readRaw

    App->>ENC: Encoder_Update(pEncoder, ts)
    ENC->>HW: pEncoder->readRaw(pEncoder, &rawData)
    HW-->>ENC: ENCODER_RESULT_OK (rawData)
    
    Note over ENC: 1. 첫 주기 시 prevPositionPulse = rawPulse 가드 처리
    
    alt type == ENCODER_TYPE_SINGLETURN
        Note over ENC: 2.1 변화량 산출: diffPulse = rawPulse - prevPositionPulse
        Note over ENC: 2.2 랩어라운드 보정:<br/>if (diff > PPR/2) diff -= PPR<br/>else if (diff < -PPR/2) diff += PPR
        Note over ENC: 2.3 다회전 누적: actualPositionPulse += diffPulse
    else type == ENCODER_TYPE_MULTITURN
        Note over ENC: 3.1 직접 동기화: actualPositionPulse = rawPulse
        Note over ENC: 3.2 변화량 산출: diffPulse = rawPulse - prevPositionPulse
    else type == ENCODER_TYPE_COMBINED
        Note over ENC: 4.1 회전수 저장 및 결합 계산:<br/>actualMultiTurnCount = multiTurnCount<br/>actualPositionPulse = (actualMultiTurnCount * PPR) + rawPulse
        Note over ENC: 4.2 변화량 산출: diffPulse = actualPositionPulse - prevPositionPulse
    end

    Note over ENC: 5. 라디안 변환: actualPositionRad = actualPositionPulse * (2 * PI / PPR)
    Note over ENC: 6. 속도 변환 (LPF): calcVel = diffPulse * (2 * PI / PPR) / ts
    Note over ENC: actualVelocityRadSec += (calcVel - actualVelocityRadSec) * lpfAlpha
    
    alt abs(actualVelocityRadSec) >= limitMaxSpeedRadSec
        Note over ENC: state = ENCODER_RESULT_OVERSPEED
    else
        Note over ENC: state = ENCODER_RESULT_OK
    end
    Note over ENC: prevPositionPulse = actualPositionPulse (Combined인 경우) 또는 rawPulse (그 외)

    App->>App: (Ctrl_Update 루프 내 구동)
    App->>ENC: encoder_get_data(pEncoder, &pos, &vel)
    ENC-->>App: actualPositionRad, actualVelocityRadSec
```

## 5. 단위 테스트 설계 (Test Strategy)
Mock Encoder 모듈(`mocks/mock_encoder.c`)에서 `register_encoder_mock(encoder_t* pEncoderInterface)`를 구현하고 `DRIVER_REGISTER`로 등록한다.
- **NormalFeedbackCalc**: 모터 회전 상태를 가정한 점진적인 펄스 증가 시나리오를 주입하여, 정확한 라디안 위치 변환 및 속도 필터링 수렴값을 검증한다.
- **OverSpeedFault**: 가상 펄스 변화를 급격히 주입하여 속도가 `limitMaxSpeedRadSec` 한계를 넘어섰을 때 즉각 `ENCODER_RESULT_OVERSPEED` 에러 상태로 전이되는지 입증한다.
- **MultiTurnOverflow**: 32비트 정수 펄스 오버플로우/언더플로우 경계 부근에서도 다회전 위치 계산의 물리적 연속성이 파괴되지 않고 정밀 연산되는지 확인한다.
- **NullPointerTest**: 초기화 안 된 포인터 주입 시 `ENCODER_RESULT_INVALID_PARAM` 에러 예외 처리가 작동되는지 확인한다.
