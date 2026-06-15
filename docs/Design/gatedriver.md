# GateDriver (gatedriver) Module Design

## 1. 개요 (Overview)
본 설계 문서는 GateDriver 모듈의 Driver Abstraction Layer (DAL) 구조 및 세부 API 규격을 명세한다. 타 모듈의 구조적 일관성을 유지하면서, 하이브리드(이중 안전) 차단 제어와 상태 래치(Latch) 로직을 안전하게 처리하도록 설계되었다.

## 2. 데이터 구조 설계 (Data Structures)

### 2.1 GateDriver Result Enum
모듈의 동작 결과 및 보호 상태를 표현하는 반환형 열거형을 정의한다.
```c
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
```

### 2.1.1 PwmDuty 3상 듀티 타입
드라이브 코어의 SVPWM 출력을 출력단으로 전달하기 위한 DAL 자체 값 타입. Control 계층의 `SVPWM_t`를 참조하지 않아 DAL→Control 의존 역전을 방지한다.
```c
/**
 * @brief 3상 PWM 듀티 명령 (정규화 0.0 ~ 1.0)
 */
typedef struct {
    float dutyU;                 // U상 듀티 [0.0 ~ 1.0]
    float dutyV;                 // V상 듀티 [0.0 ~ 1.0]
    float dutyW;                 // W상 듀티 [0.0 ~ 1.0]
} PwmDuty_t;
```

### 2.2 GateDriver Interface Structure
설정 변수, 현재 제어 및 에러 상태, 그리고 하드웨어 함수 포인터들을 집약한 `GateDriverInterface_t` 구조체 설계이다.
```c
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
    GateDriverResult_t (*writeDuty)(struct GateDriverInterface* pInterface, PwmDuty_t duty);
} GateDriverInterface_t;
```

## 3. 모듈 아키텍처 및 API (Architecture & API)

### 3.1 DAL 레이어 드라이버 연결 (gatedriver.h 선언)
동적/정적 하드웨어 주입을 위한 드라이버 등록 및 해제용 전역 함수 포인터 매핑 구조를 유지한다.
```c
extern void (*fp_register_gatedriver)(GateDriverInterface_t* pGateDriverInterface);
extern void (*fp_unregister_gatedriver)(GateDriverInterface_t* pGateDriverInterface);
```

### 3.2 공통 API 규격
```c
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
 * Fault 래치 상태에서는 명령 듀티를 무시하고 0 듀티를 강제 출력 후 FAULT 반환(하드 안전).
 * 물리 Enable 인터록은 별개 경로(Enable/Disable) 및 바인딩/하드웨어가 담당.
 *
 * @param pInterface GateDriver 인스턴스 포인터
 * @param duty 3상 정규화 듀티 명령 (0.0 ~ 1.0)
 * @return GateDriverResult_t 동작 결과 (Fault 시 0 듀티 강제 후 FAULT)
 */
GateDriverResult_t GateDriver_SetDuty(GateDriverInterface_t* pInterface, PwmDuty_t duty);

/**
 * @brief 현재 GateDriver의 에러/상태 반환
 * 
 * @param pInterface GateDriver 인스턴스 포인터
 * @return GateDriverResult_t 현재 상태 정보
 */
GateDriverResult_t GateDriver_GetState(const GateDriverInterface_t* pInterface);
```

## 4. 로직 흐름 및 상태 전이 (Sequence & State Diagram)

### 4.1 상태 전이 다이어그램 (State Transition Diagram)
```mermaid
stateDiagram-v2
    [*] --> FAULT_CHECK_ON_INIT : 초기화
    
    state FAULT_CHECK_ON_INIT {
        [*] --> CheckFaultPin
        CheckFaultPin --> InitFault : Fault Pin Active
        CheckFaultPin --> InitOk : Fault Pin Inactive
    }
    
    InitFault --> STATE_FAULT : 초기 시동 시 Fault 감지
    InitOk --> STATE_DISABLED : 정상 초기화 (기본 Disable)
    
    STATE_DISABLED --> STATE_ENABLED : GateDriver_Enable() 호출
    STATE_ENABLED --> STATE_DISABLED : GateDriver_Disable() 호출
    
    STATE_ENABLED --> STATE_FAULT : 물리 Fault 감지 (Update 루프 혹은 readFault)
    STATE_DISABLED --> STATE_FAULT : 물리 Fault 감지 (Update 루프 혹은 readFault)
    
    STATE_FAULT --> STATE_DISABLED : GateDriver_ClearFault() 호출\n[조건: 물리 Fault Pin Inactive]
```

### 4.2 이중 안전 차단 시퀀스 다이어그램 (Double-Safety Shutdown Sequence)
```mermaid
sequenceDiagram
    participant App as Control Loop
    participant Gate as GateDriver_Update
    participant HW as Mock_readFault / writeGateEnable

    App->>Gate: GateDriver_Update(pInterface)
    
    rect rgb(240, 240, 240)
        Note over Gate: 예외 처리: pInterface 또는 함수 포인터가 NULL일 때 HW 차단 후 INVALID_PARAM 반환
    end

    Gate->>HW: pInterface->readFault(pInterface, &isPhysFaultActive)
    HW-->>Gate: GATEDRIVER_RESULT_OK (Fault 감지됨)
    
    alt isPhysFaultActive == true
        Note over Gate: state = GATEDRIVER_RESULT_FAULT (오류 래치)
        Gate->>HW: pInterface->writeGateEnable(pInterface, false) [SW 중복 차단 강제]
        HW-->>Gate: GATEDRIVER_RESULT_OK
        Note over Gate: isGateEnabled = false
    end

    Gate-->>App: GATEDRIVER_RESULT_FAULT
```

### 4.3 오류 래치 해제 시퀀스 다이어그램 (Clear Fault Sequence)
```mermaid
sequenceDiagram
    participant App as Control Loop
    participant Gate as GateDriver_ClearFault
    participant HW as readFault / writeFaultReset

    App->>Gate: GateDriver_ClearFault(pInterface)
    
    Gate->>HW: pInterface->readFault(pInterface, &isPhysFaultActive)
    HW-->>Gate: GATEDRIVER_RESULT_OK (InActive 상태로 복구됨)

    alt isPhysFaultActive == false
        Gate->>HW: pInterface->writeFaultReset(pInterface) [리셋 펄스 인가]
        HW-->>Gate: GATEDRIVER_RESULT_OK
        Note over Gate: state = GATEDRIVER_RESULT_OK (정상 복귀)
        Note over Gate: (단, Gate Enable은 사용자가 수동으로 다시 호출해야 함)
    else isPhysFaultActive == true
        Note over Gate: 물리적 Fault가 복구되지 않아 Clear 거부
        Note over Gate: state = GATEDRIVER_RESULT_FAULT 유지
    end

    Gate-->>App: GateDriverResult
```

## 5. 단위 테스트 설계 (Test Strategy)
Mock GateDriver 모듈(`mocks/mock_gatedriver.c`)을 작성하고 다음 테스트 케이스를 구현하여 완벽히 품질을 통제한다.
* **InitializationSafety**: 초기화 후 상태는 무조건 `GATEDRIVER_RESULT_OK` 및 `isGateEnabled == false` 여야 함 (물리 Fault 없을 시).
* **EnableAndDisable**: 정상 상태에서 Gate 활성화/비활성화 제어 시 핀 제어 명령 및 상태 추적 검증.
* **DoubleSafetyShutdown**: `GateDriver_Update()` 중 물리 Fault가 감지되는 즉시 핀 출력이 Disable로 강제 전이되고 래치되는지 검증.
* **FaultLatchAndClear**: 물리 Fault가 해제되어도 Clear API를 호출하기 전까지는 에러 상태가 계속 유지되며, 물리 Fault가 실제 비활성화되었을 때만 Clear 처리가 통과하고 HW Reset 핀 제어가 작동하는지 검증.
* **NullParameterHandling**: 입력 인자가 NULL이거나 함수 포인터가 없을 때 즉시 `GATEDRIVER_RESULT_INVALID_PARAM`을 리턴하며 시스템을 안전하게 차단하는지 입증.
* **SetDutyForwardsWhenNotFault**: 정상 상태에서 `GateDriver_SetDuty`가 명령 듀티를 바인딩 구현(`writeDuty`)으로 그대로 전달하는지 `Mock_GateDriver_GetLastDuty`로 검증.
* **SetDutyForcesZeroOnFault**: Fault 래치 상태에서 비-0 듀티 명령을 내려도 0 듀티가 강제 출력되고 `GATEDRIVER_RESULT_FAULT`가 반환되는지 검증(하드 안전).
* **SetDutyNullHandling**: 인스턴스 NULL 또는 `writeDuty` 함수 포인터 부재 시 `GATEDRIVER_RESULT_INVALID_PARAM` 반환 검증.
