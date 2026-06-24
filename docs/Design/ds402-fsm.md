# DS402 (CiA 402) 드라이브 상태머신

> 드라이브 전원·구동 상태를 표준화한 상태머신. 상위(마스터)가 Controlword(0x6040)로 명령,
> 드라이브가 Statusword(0x6041)로 보고. 백그라운드 루프(DriveApp_BackgroundStep)에서 돌며
> "지금 모터에 토크를 걸어도 되는가(게이트 enable)"를 결정한다.
> 모드 전환의 "정지"는 Quick Stop이 담당(→ [[mode-switching]]).

## 1. 8-상태 (CiA 402)

```
Not Ready → Switch On Disabled → Ready to Switch On → Switched On → Operation Enabled
                  ↑                                                        │
                  └──────── Quick Stop Active ←──(Quick Stop)─────────────┘
   (any) ──(보호트립)──→ Fault Reaction Active → Fault ──(Fault Reset)──→ Switch On Disabled
```

게이트 출력은 **오직 Operation Enabled (+ Quick Stop 감속 중)에서만 ON**. 그 외 전부 OFF(코스트/정지).

> 비유: 자동차 시동 절차. 키 꽂기(Ready)→ACC(Switched On)→시동 ON(Operation Enabled)이라야
> 가속 페달(제어 루프)이 바퀴에 전달된다. 고장=중립(Fault), 비상정지=Quick Stop.

## 2. Controlword 디코드 (비트마스크)

| 명령 | `cw & mask == val` | 효과 |
|---|---|---|
| Shutdown | `&0x87 == 0x06` | → Ready to Switch On |
| Switch On / Disable Operation | `&0x8F == 0x07` | → Switched On (Op→Switched On) |
| Enable Operation | `&0x8F == 0x0F` | → Operation Enabled |
| Disable Voltage | `&0x82 == 0x00` | → Switch On Disabled |
| Quick Stop | `&0x86 == 0x02` | → Quick Stop Active |
| Fault Reset | `&0x80` 상승에지 | Fault → Switch On Disabled |

Enable Operation(0x0F)은 Switch On 마스크(0x07)와 구분됨(bit3). Fault Reset은 bit7 상승에지로 별도 처리.

## 3. Statusword 인코딩 (상태별 고정값)

| 상태 | Statusword | 활성 비트 |
|---|---|---|
| Not Ready to Switch On | `0x0000` | — |
| Switch On Disabled | `0x0040` | b6 |
| Ready to Switch On | `0x0031` | b0,b4,b5 |
| Switched On | `0x0033` | b0,b1,b4,b5 |
| Operation Enabled | `0x0037` | b0,b1,b2,b4,b5 |
| Quick Stop Active | `0x0017` | b0,b1,b2,b4 (b5=0) |
| Fault Reaction Active | `0x001F` | b0,b1,b2,b3,b4 |
| Fault | `0x0008` | b3 |

(b0 Ready, b1 SwitchedOn, b2 OpEnabled, b3 Fault, b4 VoltageEnabled, b5 QuickStop(active-low), b6 SwitchOnDisabled)

## 4. 모듈 분리

**`APP/drive_ds402.{h,c}` (순수 C, DriveCore 비의존)** — 추상 입력만 받는다:

```c
typedef enum { DS402_QUICKSTOP_DISABLE_DRIVE = 0,
               DS402_QUICKSTOP_RAMP_THEN_DISABLE = 2 } Ds402QuickStopOption_t;

typedef struct { bool faultPresent; bool quickStopComplete; } Ds402Inputs_t;

typedef struct {
    Ds402State_t state;
    uint16_t     controlword;
    bool         prevFaultResetBit;        // bit7 에지 검출
    Ds402QuickStopOption_t quickStopOption; // 확장 여지(기본 RAMP_THEN_DISABLE)
    int8_t       modeOfOperation;          // 0x6060 (요청)
    int8_t       modeOfOperationDisplay;   // 0x6061 (실제 적용)
} Ds402_t;

void     Ds402_Init(Ds402_t*);
void     Ds402_SetControlword(Ds402_t*, uint16_t cw);
void     Ds402_Update(Ds402_t*, const Ds402Inputs_t*);  // 명령+이벤트 → 상태천이
uint16_t Ds402_Statusword(const Ds402_t*);
bool     Ds402_PowerStageEnabled(const Ds402_t*);       // 게이트 ON 여부
bool     Ds402_QuickStopActive(const Ds402_t*);
```

Quick Stop 정책: `RAMP_THEN_DISABLE`(기본)은 Quick Stop Active에서 감속(상위가 속도0 지령)→정지
(`quickStopComplete`)되면 Switch On Disabled로 자동천이(transition 12). `DISABLE_DRIVE`는 즉시 차단.
`quickStopOption` 필드로 추후 옵션(감속 후 Quick Stop Active 유지 등) 확장.

PowerStageEnabled = `OPERATION_ENABLED || (QUICK_STOP_ACTIVE && option==RAMP_THEN_DISABLE)`.

## 5. DriveApp 글루 (FSM ↔ DriveCore)

```c
DriveApp_BackgroundStep:
    in = { core.protectionTripped, |snapVel| < ε }   // 보호·정지 이벤트 주입
    Ds402_Update(&ds402, &in)
    Ds402_PowerStageEnabled ? GateDriver_Enable : GateDriver_Disable
    Ds402_QuickStopActive   → DriveCore_SetTargetVelocity(0)   // 급정지 감속
```
+ `DriveApp_SetControlword / DriveApp_GetStatusword`.
+ `DriveApp_SetModeOfOperation(int8_t)` — DS402 모드코드(1=PP,3=PV,4=TQ; 8/9/10=CSP/CSV/CST)를
  `DriveMode_t`(POSITION/VELOCITY/CURRENT)로 매핑 → `DriveCore_SetMode` + 0x6061 display 갱신.

**게이트 OFF 시 출력**: `DriveCore_CurrentControl`이 `isGateEnabled`를 존중 — OFF면 중립 듀티
(0.5=0전압, 코스트) + 전류/외측 PI 적분기 리셋(windup 방지). 재-enable 시 무충격.

## 6. 기존 작업 연결

- `simBindDrivers`의 무조건 Enable은 유지(=초기 전원 인가 상태; FSM 미사용 단위테스트 호환).
  전체 앱 루프에서는 **FSM이 매 백그라운드 사이클 게이트를 권위적으로 제어**.
- `sinaxis_node`는 Statusword를 보고 Controlword를 순차 발행(0x06→0x07→0x0F)하는
  미니 마스터 시퀀서로 Operation Enabled까지 자동 진입(실제 마스터 동작 모사).

## 7. 테스트 (TDD)

순수 FSM(`Tests/test_ds402.cpp`):
1. 부팅 → (Update) Switch On Disabled 자동 진입
2. 표준 시동 시퀀스(Shutdown→Switch On→Enable Operation) 상태·Statusword 일치
3. Disable Voltage → Switch On Disabled
4. Quick Stop: Op Enabled → Quick Stop Active →(quickStopComplete)→ Switch On Disabled
5. 보호트립 → Fault Reaction → Fault, Fault Reset 에지 → 복귀(고장 해소 시만)
6. PowerStageEnabled는 Op Enabled(+RAMP Quick Stop)에서만 true
7. Modes of Operation 매핑(1/3/4 → POSITION/VELOCITY/CURRENT, display 갱신)

통합(`Tests/test_drive_scheduler.cpp` 또는 sim_bridge): 시동 시퀀스 완료해야 게이트 enable,
운전 중 보호트립 → 게이트 OFF + Fault 천이.
