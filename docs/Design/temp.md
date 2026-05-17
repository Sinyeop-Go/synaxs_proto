# Temperature (temp) Module Design

## 1. 개요 (Overview)
본 설계 문서는 Temperature(온도) 모듈의 Driver Abstraction Layer (DAL) 구조를 명세한다. VDC 모듈의 아키텍처 사상을 유지하면서, **NTC 서미스터 등 비선형 온도 센서의 유연한 변환(LUT 또는 수식 기반)**을 지원할 수 있도록 함수 포인터 기반의 주입(Injection) 설계를 추가했다. 코딩 컨벤션(camelCase 변수명 등)을 엄격히 준수한다.

## 2. 데이터 구조 설계 (Data Structures)

### 2.1 Temperature Result Enum
온도 모듈의 상태와 에러를 표현하는 반환형 열거형을 정의한다.
```c
/**
 * @brief Temperature Result Enum
 */
typedef enum {
    TEMP_RESULT_OK = 0,
    TEMP_REGISTER_FAIL,
    TEMP_RESULT_HW_ERR,
    TEMP_RESULT_OTP,             // Over-Temperature Protection (과온 보호)
    TEMP_RESULT_UTP,             // Under-Temperature Protection (저온 보호)
    TEMP_RESULT_TIMEOUT,
    TEMP_RESULT_INVALID_PARAM
} TempResult_t;
```

### 2.2 Temperature Interface Structure
설정, 상태, 하드웨어 함수 포인터, 그리고 유연한 온도 변환 함수 포인터를 하나의 `TempInterface_t` 인터페이스 구조체 안에 정의한다.
```c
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
    void* pConversionContext;    // 변환 로직용 데이터 (e.g. LUT 포인터, Steinhart-Hart 상수 등)

    // 함수 포인터 분리
    // 1. Raw ADC 읽기 (하드웨어 종속)
    TempResult_t (*readRaw)(struct TempInterface* pTempInterface, uint16_t* pRawValue);
    // 2. Raw 값 -> 온도(Celsius) 변환 로직 주입 (센서 특성 종속)
    float (*convertRawToTemp)(uint16_t rawValue, void* pContext);
} TempInterface_t;
```

## 3. 모듈 아키텍처 및 인터페이스 연동 (Architecture)

### 3.1 DAL 레이어 드라이버 연결
다른 DAL 드라이버와 마찬가지로 `DAL/drivers.h` 및 전역 함수 포인터를 사용해 하드웨어 Mock 또는 실제 드라이버 등록을 지원한다.
```c
// 드라이버 등록/해제용 전역 함수 포인터 (temp.h 선언)
extern void (*fp_register_temp)(TempInterface_t* pTempInterface);
extern void (*fp_unregister_temp)(TempInterface_t* pTempInterface);
```

### 3.2 Temperature 공통 API
```c
TempResult_t Temp_Update(TempInterface_t* pTempInterface);
float Temp_GetTemperature(const TempInterface_t* pTempInterface);
TempResult_t Temp_GetState(const TempInterface_t* pTempInterface);
```

## 4. 로직 흐름 (Sequence Diagram)

```mermaid
sequenceDiagram
    participant App as Control Loop
    participant Temp as Temp_Update
    participant HW as Mock_readRaw
    participant Func as convertRawToTemp

    App->>Temp: Temp_Update(pTempInterface)
    
    rect rgb(240, 240, 240)
        Note over Temp: 예외 처리: convertRawToTemp 혹은 readRaw가 NULL일 경우 INVALID_PARAM 반환
    end

    Temp->>HW: pTempInterface->readRaw(pTempInterface, &rawAdc)
    HW-->>Temp: TEMP_RESULT_OK
    
    Temp->>Func: convertRawToTemp(rawAdc, pConversionContext)
    Func-->>Temp: measuredTemp (물리적 온도 [C])
    
    Note over Temp: 1. LPF 필터: actualTemperature += (measuredTemp - actualTemperature) * lpfAlpha
    
    alt actualTemperature >= limitMaxTemp
        Note over Temp: state = TEMP_RESULT_OTP (과온)
    else actualTemperature <= limitMinTemp
        Note over Temp: state = TEMP_RESULT_UTP (저온)
    else
        Note over Temp: state = TEMP_RESULT_OK
    end

    App->>Temp: Temp_GetTemperature(pTempInterface)
    Temp-->>App: actualTemperature
```

## 5. 단위 테스트 설계 (Test Strategy)
Mock Temperature 모듈(`mocks/mock_temp.c`)에서 `register_temp_mock(TempInterface_t* pTempInterface)`을 제공한다.
- **CustomConversionAndScaling**: `convertRawToTemp` 함수에 선형/비선형 Mock 변환 함수를 매핑하여 스케일링이 정확하게 일어나는지 검증한다.
- **FilteringOperation**: 필터 계수 `lpfAlpha`에 따른 이동 필터 수렴 연산을 검증한다.
- **OTP_Trigger / UTP_Trigger**: 과온 및 저온 임계값을 초과/미달하도록 입력을 조정하여 `TEMP_RESULT_OTP` 및 `TEMP_RESULT_UTP` 상태 전이가 정상 작동하는지 확인한다.
- **HardwareError**: `readRaw`에서 하드웨어 오류 코드를 반환할 때의 상태 전파를 확인한다.
- **NullPointerHandling**: `NULL` 파라미터 또는 핵심 변환 함수 포인터 누락 시 `TEMP_RESULT_INVALID_PARAM`을 리턴하는 예외 처리를 검증한다.
