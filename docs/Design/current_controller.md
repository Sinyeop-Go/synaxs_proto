# Design Specification: Current Controller Module

## 1. 시스템 아키텍처 및 데이터 흐름 (Architecture & Data Flow)

전류 제어기(`CurrentController`)는 상위 캐스케이드 루프(속도/위치) 및 하드웨어 게이트 드라이버 계층과 직접적인 의존성 없이, 완벽하게 분리된 수학적 제어 도메인으로 작동한다.

```mermaid
graph TD
    subgraph Upper Level Loop (e.g. Velocity Control)
        Ref[Target Id/Iq Generation]
    end

    subgraph Control Domain (Current Controller)
        CC[CurrentController Instance]
        FOC_Fwd[Clarke / Park Transformation]
        PID_DQ[Id / Iq PI Control with Anti-Windup]
        FOC_Inv[Inverse Park Transformation]
        SVPWM_Mod[SVPWM Modulation]
    end

    subgraph Device Abstraction Layer (DAL)
        Sensors[3-Phase Current DAL & Vdc DAL]
        GateDriver[Gate Driver PWM Output]
    end

    %% 데이터 흐름
    Ref -->|1. targetIdAmp / targetIqAmp| CC
    Sensors -->|2. physical Feedback currents & Vdc| CC
    CC --> FOC_Fwd
    FOC_Fwd --> PID_DQ
    PID_DQ --> FOC_Inv
    FOC_Inv --> SVPWM_Mod
    SVPWM_Mod -->|3. SVPWM_t outDutyU/V/W| GateDriver
```

---

## 2. 모듈 상세 설계 (Module Detailed Design)

### 2.1 주요 데이터 구조 (Data Structures)

`coding_convention.md`를 엄격히 준수하여 모든 멤버 변수는 소문자로 시작하는 `camelCase`와 명확한 물리 단위 접미사(`Amp`, `Rad`, `Vdc`, `Sec`, `Volt`)를 적용한다. 구조체 타입 명칭은 `PascalCase`를 따른다.

#### 2.1.1 `CurrentControllerInput` 및 `CurrentController` (구조체)
전류 제어기 입력 파라미터 구조체와 제어기 상태 데이터/PI 제어 상태를 관리하는 구조체이다. `coding_convention.md`에 정의된 매개변수 개수 제한(4개 이하)을 완벽히 준수하기 위해 모든 실시간 입력 변수들을 `CurrentControllerInput` 구조체로 바인딩한다.

```c
typedef struct {
    float targetIdAmp;                   // 목표 d축 전류 [Amp]
    float targetIqAmp;                   // 목표 q축 전류 [Amp]
    float actualCurrentUamp;             // 실제 U상 전류 피드백 [Amp]
    float actualCurrentVamp;             // 실제 V상 전류 피드백 [Amp]
    float actualCurrentWamp;             // 실제 W상 전류 피드백 [Amp]
    float rotorAngleRad;                 // 입력된 로터 전기각 [Rad]
    float dcLinkVoltageVdc;              // 입력된 DC 링크 전압 [Vdc]
} CurrentControllerInput;

typedef struct {
    /* 1. 제어기 상태 블록 (PI Controllers) */
    PID_Controller_t pidId;              // d축 전류 제어용 PI 인스턴스
    PID_Controller_t pidIq;              // q축 전류 제어용 PI 인스턴스

    /* 2. 제어 주기 및 물리 제한 파라미터 (Control Parameters) */
    float samplingTimeSec;               // 제어 주기 [Sec]
    float limitMaxOutputVoltageVolt;     // 최대 출력 한계 전압 [Volt]
    
    /* 3. 입력 상태 모니터링 변수 (States) */
    CurrentControllerInput input;        // 최근 입력 상태 모니터링
} CurrentController;
```

---

## 3. API 인터페이스 설계 (API Specification)

헤더 파일 규칙(`header_format.md`)에 따라 공개 API는 다음과 같이 정의된다.

### 3.1 `void CurrentController_Init(CurrentController* pController, float gainKp, float gainKi, float samplingTimeSec)`
*   **설명**: 전류 제어기 인스턴스의 내부 PI 루프 및 제어 주기를 초기화한다.
*   **입력 매개변수**:
    *   `pController`: 대상 `CurrentController` 구조체 인스턴스 포인터.
    *   `gainKp`: 비례 제어 게인 ($K_p$).
    *   `gainKi`: 적분 제어 게인 ($K_i$).
    *   `samplingTimeSec`: 제어 주기 단위 [초].
*   **비고**: d축과 q축 제어기는 전기적 시정수가 동일하므로 동일한 게인($K_p, K_i$)을 공유하도록 설정한다. 초기화 시점의 전압 출력 제한 범위는 임시 디폴트 값으로 설정된다.

### 3.2 `SVPWM_t CurrentController_Update(...)`
*   **선언**:
    ```c
    SVPWM_t CurrentController_Update(
        CurrentController* pController,
        const CurrentControllerInput* pInput
    );
    ```
*   **설명**: 3상 전류 피드백 값, 목표 전류 지령, 전기각 및 전압을 주입받아 Clark/Park 변환을 수행하고, d/q축 전류를 목표값으로 추종하기 위한 전압 지령을 PI 연산한 후, 역 Park 변환 및 SVPWM 모듈레이션을 거쳐 최종 3상 Duty Cycle을 산출한다.
*   **반환값**: `SVPWM_t` 구조체 (3상 듀티비 `duty_u`, `duty_v`, `duty_w`를 `0.0f ~ 1.0f` 범위의 값으로 소유).

---

## 4. 핵심 제어 시퀀스 흐름 (Detailed Control Flow)

### 4.1 전류 루프 실행 시퀀스
전류 제어기 업데이트 함수(`CurrentController_Update`)가 호출될 때 수행되는 실시간 수치 연산 흐름이다.

```mermaid
sequenceDiagram
    autonumber
    participant App as Control Interrupt Task
    participant CC as CurrentController
    participant FOC as FOC Library (foc.h)
    participant PID as PID Library (pid.h)

    App->>CC: CurrentController_Update(pController, pInput)
    
    %% 1. 피드백 및 타겟 저장
    Note over CC: Copy pInput to internal controller->input state<br/>Calculate limitMaxOutputVoltageVolt = vdc / sqrt(3)
    
    %% 2. Clark / Park
    CC->>FOC: FOC_Clark({iu, iv, iw})
    FOC-->>CC: AlphaBeta_t (abCurr)
    CC->>FOC: FOC_Park(abCurr, rotorAngleRad)
    FOC-->>CC: DQ_t (dqCurr)

    %% 3. PI Control & Saturation
    Note over CC: Dynamically update output limits of pidId and pidIq<br/>to limitMaxOutputVoltageVolt
    CC->>PID: PID_Step(&pidId, targetIdAmp, dqCurr.d)
    PID-->>CC: vdVolt
    CC->>PID: PID_Step(&pidIq, targetIqAmp, dqCurr.q)
    PID-->>CC: vqVolt

    %% 4. Inverse Park
    CC->>FOC: FOC_InvPark({vdVolt, vqVolt}, rotorAngleRad)
    FOC-->>CC: AlphaBeta_t (abVolt)

    %% 5. SVPWM Output
    CC->>FOC: FOC_SVPWM(abVolt, vdc)
    FOC-->>CC: SVPWM_t (pwmOut)
    
    CC-->>App: Return pwmOut
```

---

## 5. 의사결정 로그 (Decision Log)

| 결정 사항 (Decision) | 고려한 대안 (Alternatives) | 선택 및 설계 사유 (Rationale) |
| :--- | :--- | :--- |
| **A. 완전 분리형 인터페이스 설계** | B. 드라이버(DAL) 구조체 포인터를 내부에 내장하여 직접 데이터 취득 및 구동하는 방식 | 드라이버 계층(DAL)과의 직접적인 커플링을 끊어, 테스트 시 완벽한 단위 테스트(Unit Test)가 가능하도록 만들기 위함. 입력과 출력을 순수 수학적 영역으로 격리하여 시뮬레이터 환경 및 제어 테스트 하네스와의 호환성을 극대화함. |
| **B. 동적 전압 한계 업데이트** | 고정 상수 기반 전압 Saturation 제한 | DC 링크 전압($V_{dc}$)은 부하의 가감속 상태에 따라 지속적으로 변동하므로, 매 주기마다 실시간 $V_{dc}$를 기반으로 PI 제어기의 출력 한계 포화 영역($V_{limit} = \frac{V_{dc}}{\sqrt{3}}$)을 동적으로 갱신하여 인버터 제어 물리 한계 내에서 최대의 성능을 발휘하도록 설계함. |
