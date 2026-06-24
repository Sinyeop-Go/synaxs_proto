# 런타임 모드 전환 (Mode Switching)

> 속도/위치/토크 모드를 드라이브 운전 중에 안전하게 전환한다.
> DS402 *Modes of Operation* 의 최소 선행 구현(A안). 풀 상태머신(feat-ds402-fsm)은 이 위에 얹는다.

## 1. 문제

기존 구조는 모드가 **부팅 때 "어떤 훅이 NULL이 아니냐"로 암묵 결정**되어, 런타임 전환 시 세 가지가 문제였다.

1. **루프 선택** — 속도→위치 전환하려면 훅을 등록/해제해야 함.
2. **ISR 레이스** — 훅을 백그라운드에서 바꾸는 순간 ISR이 반쯤 바뀐 상태로 한 박동 실행 가능.
3. **적분기 windup** — 꺼졌던 외측 루프의 적분값이 남아 전환 순간 토크가 튐.

## 2. 해법 개요

모드를 **명시적 `mode` 변수**로 만들고, 스케줄러가 그 값으로 루프 실행을 게이팅한다. 훅은 부팅 때 모두 등록하되 **실행 여부는 mode가 결정**.

```c
typedef enum {
    DRIVE_MODE_CURRENT  = 0,  // 토크: 전류 루프만 (targetIq 직접 지령)
    DRIVE_MODE_VELOCITY = 1,  // 속도: 속도 + 전류
    DRIVE_MODE_POSITION = 2,  // 위치: 위치 + 속도 + 전류
} DriveMode_t;
```

`DriveCore_t.mode` 한 칸 추가. 기본값 `DRIVE_MODE_CURRENT`(부팅 직후 무회전, 가장 안전).

## 3. 스케줄러 게이팅 (DriveScheduler_Tick)

분주 박자 + 훅 NULL 검사에 **mode 검사**를 AND로 추가한다.

```c
const DriveMode_t mode = pCore->mode;
const bool runPosition = (mode == DRIVE_MODE_POSITION);
const bool runSpeed    = (mode == DRIVE_MODE_POSITION || mode == DRIVE_MODE_VELOCITY);

if (runPosition && (tick % positionDivider == 0) && positionLoopHook) positionLoopHook(core);
if (runSpeed    && (tick % speedDivider    == 0) && speedLoopHook)    speedLoopHook(core);
DriveCore_CurrentControl(core);   // 전류는 항상
```

전류 루프는 모드와 무관하게 매 박동 실행(게이트가 켜져 있는 한).

## 4. 무충격 전환 (DriveCore_SetMode) — 핵심

```c
void DriveCore_SetMode(DriveCore_t* pCore, DriveMode_t newMode);
```

**규칙: 새 모드에서 활성화되는 외측 루프마다 ① 적분기 리셋 + ② 목표를 현재 측정값으로 씨딩.**
씨딩하면 전환 순간 오차가 0이라 PI 출력이 안 튄다(bumpless transfer).

```
DriveCore_SetMode(core, newMode):
    if newMode 가 위치 포함:  PID_Reset(pidPosition); targetPositionRad    = snapMechAngleRad
    if newMode 가 속도 포함:  PID_Reset(pidSpeed);    targetVelocityRadSec = snapMechVelRadSec
    if newMode == CURRENT:    targetIqAmp = 0          // 이후 SetTargetCurrent 로 지령
    core->mode = newMode      // ★ 반드시 마지막 (ISR 원자성)
```

> 비유: 크루즈컨트롤(속도)→차선유지(위치)로 넘길 때, 넘기는 순간의 **현재 위치를 새 목표**로 잡아주면 핸들이 홱 돌지 않는다. 그게 `targetPositionRad = snapMechAngleRad`(현재 위치를 목표로 = 오차 0).

전류 제어기 적분기는 모드 전환 시 **건드리지 않는다**(전류 루프는 항상 돌고 있으므로).

### 회전 중 전환

`SetMode`는 속도와 무관하게 **즉시 전환**하되, 위 씨딩으로 폭주를 막는다(선택된 정책: "무조건 전환 + 무충격 씨딩"). **권장 사용 절차는 정지 후 전환**이며, 이 절차(정지 지령→정지 확인→모드 변경)는 나중에 백그라운드의 DS402 상태머신이 담당한다.

## 5. ISR 원자성

`mode`는 enum(한 워드). Cortex-M에서 정렬된 워드 쓰기는 원자적이므로, **`core->mode =` 를 SetMode 의 맨 마지막**에 두면 ISR은 항상 "이전 모드 ⊕ 새 모드" 둘 중 하나만 본다(반쯤 바뀐 상태 없음). 씨딩 먼저, 모드 교체 마지막 — 이 순서가 안전의 핵심. 프로토타입은 크리티컬 섹션 불필요(주석으로 명시).

## 6. 사용 절차

```
[속도모드 운전 중]
  setTargetVelocity(0)         // ① 정지 지령
  (|ω| < 임계치 될 때까지 대기)  // ② 정지 확인 — 백그라운드/DS402
  setMode(POSITION)            // ③ 무충격 전환(현재 위치 씨딩)
  setTargetPosition(x)         // ④ 새 위치 지령
```

## 7. 계층별 변경

| 파일 | 변경 |
|---|---|
| `APP/drive_core.h` | `DriveMode_t` enum, `mode` 필드, `DriveCore_SetMode` 선언 |
| `APP/drive_core.c` | Init 기본값(CURRENT), `DriveCore_SetMode` 구현 |
| `APP/drive_scheduler.c` | Tick 에 mode 게이팅 추가 |
| `APP/drive_app.h/.c` | `DriveApp_SetMode` 위임 추가 |
| `ros/src/sinaxis_node.cpp` | configure → setMode → setTarget 순서로 정리 |

`Configure*Loop` 는 더 이상 mode 를 바꾸지 않는다(PI 이득 init + 훅 등록만). 모드 선택은 오직 `SetMode`.

## 8. 테스트 (TDD)

1. 기본 mode=CURRENT → 위치·속도 훅 등록돼도 전류만 실행
2. mode=VELOCITY → 속도+전류만, 위치 훅 등록돼도 위치 안 돎
3. mode=POSITION → 셋 다 각자 분주율로 실행
4. SetMode 적분기 리셋 → 와인드업된 `pidSpeed.integral` 이 0
5. 무충격 씨딩 → SetMode(POSITION) 후 `targetPositionRad == snapMechAngleRad`, SetMode(VELOCITY) 후 `targetVelocityRadSec == snapMechVelRadSec`
6. 정지 후 VELOCITY→POSITION 한 박동 → `targetIqAmp` 폭주 없음
