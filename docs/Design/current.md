# Design Specification: Current Sensor DAL Module

## 1. 시스템 아키텍처 및 데이터 흐름 (Architecture & Data Flow)

전류 센서 DAL은 모터 제어 루프와 하드웨어 ADC 드라이버 계층 간의 상호작용을 추상화한다.

```mermaid
graph TD
    subgraph Upper Level
        CL[Current Control Loop]
    end

    subgraph DAL (Device Abstraction Layer)
        CurrentDAL[Current Sensor DAL <br> current.h / current.c]
        MockCurrent[Mock Current <br> mock_current.h / mock_current.c]
    end

    subgraph HAL / Hardware
        ADC[ADC Driver / Peripheral Register]
    end

    CL -->|1. Current_Update / Get| CurrentDAL
    CurrentDAL -->|2. readRaw Function Pointer| ADC
    MockCurrent -.->|Injects Simulation Data| CurrentDAL
```

---

## 2. 모듈 상세 설계 (Module Detailed Design)

### 2.1 주요 데이터 구조 (Data Structures)

#### 2.1.1 `CurrentResult_t` (열거형)
전류 센서의 상태 및 연산 결과를 나타내는 상태 코드이다.
```c
typedef enum {
    CURRENT_RESULT_OK = 0,               // 정상 동작 상태
    CURRENT_RESULT_NOT_CALIBRATED,       // 오프셋 교정이 완료되지 않음
    CURRENT_RESULT_CALIBRATING,          // 오프셋 교정 진행 중
    CURRENT_RESULT_HW_ERR,               // ADC 읽기 실패 등 하드웨어 오류
    CURRENT_RESULT_OCP,                  // 과전류 보호(OCP) 발생 상태
    CURRENT_RESULT_INVALID_PARAM         // 널 포인터 등 매개변수 유효성 오류
} CurrentResult_t;
```

#### 2.1.2 `CurrentInterface_t` (구조체)
전류 센서 개별 채널(U/V/W 및 DC Link 등)의 설정, 상태 및 함수 포인터를 캡슐화하는 핵심 구조체이다. `coding_convention.md` 카멜 케이스(`camelCase`)를 준수한다.
```c
typedef struct CurrentInterface {
    /* 1. 설정 매개변수 (Configurations) */
    float lpfAlpha;                      // LPF 필터 계수 (0.0 ~ 1.0)
    float limitMaxCurrent;               // 과전류 임계값 [Ampere]
    float gainAmpsPerAdc;                // ADC raw -> Ampere 스케일링 게인
    uint16_t limitOcpDelayTicks;         // OCP 판정 Glitch Filter 임계 틱 수
    bool isOcpLatch;                     // true: OCP 에러 Latch 유지, false: 자동 복구

    /* 2. 상태 변수 (States) */
    float offsetAdc;                     // 오프셋 교정으로 계산된 ADC 제로점
    float actualCurrent;                 // 최종 물리 전류 값 [Ampere]
    CurrentResult_t state;               // 현재 센서 상태 코드
    bool isCalibrated;                   // 오프셋 교정 완료 여부
    bool isCalibrating;                  // 오프셋 교정 진행 여부

    /* 3. 오프셋 교정 연산용 컨텍스트 (Calibration Context) */
    uint32_t calibrationSampleCount;     // 교정에 필요한 총 샘플 수
    uint32_t calibrationSampleIndex;     // 현재 누적된 샘플 인덱스
    uint64_t calibrationSum;             // 누적된 ADC Raw 합계
    uint16_t cntOcpTicks;                // 현재 과전류가 지속된 틱 카운터

    /* 4. 하드웨어 인스턴스 및 사용자 컨텍스트 */
    void* pInstance;                     // 하드웨어 종속 인스턴스 포인터 (e.g. ADC_HandleTypeDef*)
    void* pConversionContext;            // 추가 변환 정보 컨텍스트 포인터

    /* 5. 함수 포인터 (Dependency Injection) */
    // 하드웨어 종속 ADC Raw 값을 읽는 함수
    CurrentResult_t (*readRaw)(struct CurrentInterface* pIntf, uint16_t* pRawValue);
    // ADC Raw에서 Ampere로 변환하는 외부 주입용 함수 포인터 (기본 널 허용, 널일 경우 기본 공식 적용)
    float (*convertRawToAmps)(uint16_t rawValue, float offset, float gain, void* pContext);
} CurrentInterface_t;
```

---

### 2.2 API 인터페이스 설계 (API Specification)

#### 2.2.1 `CurrentResult_t Current_Update(CurrentInterface_t* pIntf)`
- **설명**: 매 제어 주기마다 ADC 값을 수집하고 전류 변환, 필터링 및 OCP 보호 로직을 처리한다.
- **입력**: `pIntf` - 대상 전류 인터페이스 인스턴스
- **반환**: 현재 센서 상태 (`CurrentResult_t`)

#### 2.2.2 `CurrentResult_t Current_StartCalibration(CurrentInterface_t* pIntf, uint32_t sampleCount)`
- **설명**: 제로 전류 오프셋 교정 과정을 개시한다.
- **입력**: 
  - `pIntf` - 대상 전류 인터페이스 인스턴스
  - `sampleCount` - 누적할 샘플 수 (0 입력 시 `CURRENT_CALIBRATION_SAMPLES_DEFAULT` 256 사용)
- **반환**: `CURRENT_RESULT_CALIBRATING` 또는 매개변수 에러

#### 2.2.3 `CurrentResult_t Current_UpdateCalibration(CurrentInterface_t* pIntf)`
- **설명**: 주기적으로 호출되어 오프셋 샘플을 수집 및 평균 계산하여 교정을 완료한다.
- **입력**: `pIntf` - 대상 전류 인터페이스 인스턴스
- **반환**: `CURRENT_RESULT_CALIBRATING` (진행 중) 또는 `CURRENT_RESULT_OK` (완료 시)

#### 2.2.4 float `Current_GetCurrent(const CurrentInterface_t* pIntf)`
- **설명**: 필터링 및 스케일링이 왼료된 현재 전류 물리값 [Ampere]을 반환한다.

#### 2.2.5 `CurrentResult_t Current_GetState(const CurrentInterface_t* pIntf)`
- **설명**: 현재 인터페이스의 센서 상태 코드를 반환한다.

#### 2.2.6 `CurrentResult_t Current_ResetState(CurrentInterface_t* pIntf)`
- **설명**: OCP 상태 또는 에러 상태를 초기화(Clear)하고 `cntOcpTicks`를 초기화한다.

---

## 3. 핵심 시퀀스 흐름 (Detailed Sequence Flows)

### 3.1 오프셋 교정 절차
```mermaid
sequenceDiagram
    autonumber
    participant App as Control Application
    participant DAL as Current Sensor DAL
    participant HW as ADC HAL / Mock

    App->>DAL: Current_StartCalibration(pIntf, 100)
    Note over DAL: Reset calibrationSum = 0<br/>Set calibrationSampleCount = 100<br/>Set isCalibrating = true, isCalibrated = false<br/>Set state = CALIBRATING

    loop 100 Ticks
        App->>DAL: Current_UpdateCalibration(pIntf)
        DAL->>HW: readRaw(pIntf, &rawVal)
        alt Read Success
            HW-->>DAL: rawVal
            Note over DAL: calibrationSum += rawVal<br/>calibrationSampleIndex++
        else Read Fail
            HW-->>DAL: Error State
            Note over DAL: Set state = HW_ERR<br/>Set isCalibrating = false
            DAL-->>App: Return HW_ERR
        end
    end

    Note over DAL: Upon calibrationSampleIndex == 100:<br/>offsetAdc = (float)calibrationSum / 100<br/>isCalibrated = true<br/>isCalibrating = false<br/>state = OK
    DAL-->>App: Return OK (Finished)
```

### 3.2 OCP Glitch Filter 및 Latch / 복구 제어 흐름
```mermaid
sequenceDiagram
    autonumber
    participant App as Control Application
    participant DAL as Current Sensor DAL
    participant HW as ADC HAL

    App->>DAL: Current_Update(pIntf)
    Note over DAL: Check if isCalibrated == true
    DAL->>HW: readRaw(pIntf, &raw)
    HW-->>DAL: raw
    Note over DAL: Convert raw to measuredCurrent<br/>Apply LPF to actualCurrent

    alt fabsf(actualCurrent) >= limitMaxCurrent
        Note over DAL: cntOcpTicks++
        alt cntOcpTicks >= limitOcpDelayTicks
            Note over DAL: Set state = CURRENT_RESULT_OCP
        end
    else
        Note over DAL: cntOcpTicks = 0
        alt state == CURRENT_RESULT_OCP
            alt isOcpLatch == true
                Note over DAL: Keep state = CURRENT_RESULT_OCP (Latch)
            else
                Note over DAL: Set state = CURRENT_RESULT_OK (Auto Recovery)
            end
        else
            Note over DAL: Set state = CURRENT_RESULT_OK
        end
    end

    DAL-->>App: Return state
```

---

## 4. 의사결정 로그 (Decision Log)

| 결정 사항 (Decision) | 고려한 대안 (Alternatives) | 선택 및 설계 사유 (Rationale) |
| :--- | :--- | :--- |
| **A. 채널당 독립 인스턴스 설계** | B. 단일 3상 통합 구조체 설계 | 모터 상전류(U, V, W)뿐 아니라 DC 링크 전류 등 다양한 형태의 전류 측정을 동일 모듈로 유연하게 인스턴스화하여 재사용성을 극대화함. |
| **B. 런타임 동적 캘리브레이션 샘플 수 지정 + 디폴트 매크로** | 컴파일 타임 고정 매크로 | 런타임에 캘리브레이션 정밀도나 환경에 맞게 샘플 수를 변경할 수 있는 유연성을 제공하되, 파라미터가 0인 경우 기본 빌드 상수(256)를 적용하여 안정성 확보. |
| **C. OCP Glitch Filter + 런타임 Latch 설정 융합** | 단순 즉각 Latch 방식, 단순 즉각 자동 복구 방식 | 센서 일시 노이즈에 의한 오작동(False positive)을 연속 $N$회 초과 틱 필터(`limitOcpDelayTicks`)로 방어하고, 에러 확정 시 거동을 `isOcpLatch` 플래그로 결정하여 고신뢰성 산업용 수준 안전을 보장. |
