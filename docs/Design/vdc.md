# VDC (Voltage DC) Module Design

## 1. 개요 (Overview)
본 설계 문서는 VDC(DC Link 전압) 모듈의 구조를 명세한다. NVM 모듈과 동일한 아키텍처 사상을 유지하여 `VdcInterface_t` 구조체와 `DRIVER_REGISTER` 매크로를 기반으로 하드웨어 종속성을 완벽히 분리한다. 코딩 컨벤션(camelCase 변수명 등)을 엄격히 준수한다.

## 2. 데이터 구조 설계 (Data Structures)

### 2.1 VDC Result Enum
NVM의 `NVM_Result_t`와 유사하게 VDC 모듈의 상태와 에러를 표현하는 반환형 열거형을 정의한다.
```c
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
```

### 2.2 VDC Interface Structure
모든 설정, 상태, 하드웨어 함수 포인터를 하나의 `VdcInterface_t` 인터페이스 구조체 안에 정의한다.
```c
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
```

## 3. 모듈 아키텍처 및 인터페이스 연동 (Architecture)

### 3.1 DAL 레이어 드라이버 연결
NVM과 마찬가지로 `DAL/drivers.h`를 활용해 함수 포인터를 외부에 노출하고 `DRIVER_REGISTER` 매크로를 통해 하드웨어 Mock을 연동한다.
```c
// VDC 드라이버 등록/해제용 전역 함수 포인터 (vdc.h 선언)
extern void (*fp_register_vdc)(VdcInterface_t* pVdcInterface);
extern void (*fp_unregister_vdc)(VdcInterface_t* pVdcInterface);
```

### 3.2 VDC 공통 API
```c
VdcResult_t Vdc_Update(VdcInterface_t* pVdcInterface);
float Vdc_GetVoltage(const VdcInterface_t* pVdcInterface);
VdcResult_t Vdc_GetState(const VdcInterface_t* pVdcInterface);
```

## 4. 로직 흐름 (Sequence Diagram)

```mermaid
sequenceDiagram
    participant App as Control Loop
    participant VDC as Vdc_Update
    participant HW as Mock_readRaw

    App->>VDC: Vdc_Update(pVdcInterface)
    VDC->>HW: pVdcInterface->readRaw(pVdcInterface, &rawAdc)
    HW-->>VDC: VDC_RESULT_OK
    
    Note over VDC: 1. 스케일링: calcVol = rawAdc * gain + offset
    Note over VDC: 2. LPF 필터: actualVoltage += (calcVol - actualVoltage) * lpfAlpha
    
    alt actualVoltage >= limitMaxVoltage
        Note over VDC: state = VDC_RESULT_OVP
    else actualVoltage < limitMinVoltage
        Note over VDC: state = VDC_RESULT_UVP
    else
        Note over VDC: state = VDC_RESULT_OK
    end

    App->>VDC: Vdc_GetVoltage(pVdcInterface)
    VDC-->>App: actualVoltage
```

## 5. 단위 테스트 설계 (Test Strategy)
Mock VDC 모듈(`mocks/mock_vdc.c`)에서 `register_vdc_mock(VdcInterface_t* pVdcInterface)`를 구현하고 `DRIVER_REGISTER`로 등록한다.
- **NormalOperation**: 지정한 범위 내의 가상 Raw 값을 읽어들여 스케일링/필터링 정상 수행 검증.
- **OVP_Trigger / UVP_Trigger**: 허용 범위를 넘은 값을 주입하여 `Vdc_Update` 이후 상태가 OVP/UVP로 전환되는지 확인.
- **NullPointerTest**: 초기화 안 된 포인터 주입 시 `VDC_RESULT_INVALID_PARAM` 에러 핸들링 검증.
