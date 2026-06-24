# Discrete Timing — 멀티레이트 스케줄러 Design (feat-discrete-timing, M4)

## 1. 개요 (Overview)

실제 모터 드라이브의 ISR 구조를 시뮬에서 재현한다. **62.5μs(16kHz) 기본 박동**을 심장박동으로,
카운터 데시메이션으로 속도(÷2, 8kHz)·위치(÷4, 4kHz) 루프를 솎아 실행한다.
드라이브 코어 ISR(`DriveCore_CurrentIsr`)을 매 박동 호출하고, 외측 루프는 hook 함수포인터로
둔다(현재 비어 있음 — `feat-cascade-loops`가 채움). 이 스케줄러가 곧 MCU의 ADC 인터럽트
구조의 시뮬 대응물이다(이식 시 호출자만 교체).

> 대상 드라이브 사양(사용자): 1kHz 대역폭, ADC 16kHz → 62.5μs 전류제어, 125μs 속도, 250μs 위치.

## 2. 설계 결정 (Decisions)

| 항목 | 결정 | 근거 |
|------|------|------|
| 기본 박동 | **62.5μs (16kHz)** = 전류 주기 = plant 적분 dt | ADC/전류 ISR 주기. 제어 Ts·sim dt 모두 정렬. |
| 속도 루프 | 2박동마다 (÷2, 8kHz, 125μs) | 사양 |
| 위치 루프 | 4박동마다 (÷4, 4kHz, 250μs) | 사양 |
| plant 서브스텝 | **없음** | 전기 시정수 L/R=10ms ≫ 62.5μs(1/160) → 단일 Euler 안정. 불필요. |
| 외측 루프 본체 | **hook 함수포인터(NULL 허용)** | 속도·위치 PI는 `feat-cascade-loops`가 채움. M4는 케이던스 골격. |
| 실행 순서 | 위치 → 속도 → 전류 ISR | 외측(느림)이 내측 지령 갱신(표준 캐스케이드). 센서는 ISR 내부 취득(외측은 직전 측정 사용 = 실제와 동일). |

## 3. 컴포넌트 (Components)

### 3.1 (C, 신규) `APP/drive_scheduler.{h,c}`

```c
typedef struct {
    DriveCore_t* pCore;
    unsigned speedDivider;      // 2 → 8kHz
    unsigned positionDivider;   // 4 → 4kHz
    unsigned tickCounter;       // 누적 박동 수
    void (*speedLoopHook)(DriveCore_t*);     // cascade가 채움 (NULL 허용)
    void (*positionLoopHook)(DriveCore_t*);  // cascade가 채움 (NULL 허용)
} DriveScheduler_t;

void DriveScheduler_Init(DriveScheduler_t* p, DriveCore_t* pCore,
                         unsigned speedDivider, unsigned positionDivider);
/** @brief 한 기본 박동(62.5μs): 데시메이션 외측 루프 + 전류 ISR. */
void DriveScheduler_Tick(DriveScheduler_t* p);
```

`DriveScheduler_Tick` 동작 (★ 센서 1회 읽기 → 외측 루프 → 전류 제어):
```
DriveCore_ReadSensors(pCore);       // ① 센서 1회 읽기 → 스냅샷(전류·θ·ω·Vdc) + 보호
if (positionDivider>0 && tickCounter % positionDivider == 0 && positionLoopHook) positionLoopHook(pCore);  // ② 스냅샷 θ 사용
if (speedDivider>0    && tickCounter % speedDivider    == 0 && speedLoopHook)    speedLoopHook(pCore);     //    스냅샷 ω 사용
DriveCore_CurrentControl(pCore);    // ③ 스냅샷 → FOC → 듀티 (매 박동)
tickCounter++;
```

> 센서는 박동당 1회만 읽어 그 스텝의 모든 루프가 공유한다(중복 read·1-tick 지연 제거).
> drive_core는 `DriveCore_ReadSensors`(센서→스냅샷) / `DriveCore_CurrentControl`(스냅샷→FOC)로
> 분리. 외측 hook은 스냅샷(`snapMechAngleRad`/`snapMechVelRadSec`)을 사용.

### 3.2 (C++, 변경) `sim/sim_bridge`

SimBridge가 내부에 `DriveScheduler_t`를 보유하고, operator()에서 센서 주입 →
`DriveScheduler_Tick`(센서 1회 읽기 → 외측 루프 → 전류 제어) → 듀티 작동.
(외측 hook은 캐스케이드 미구성 시 NULL → 전류 전용 동작.)

### 3.3 기본 박동 정렬

`sim_runner`/테스트의 `Ts`·`dtSec`를 **62.5e-6**으로 통일(기존 1e-4 → 62.5e-6).

## 4. 검증 (TDD 계획 — RED→GREEN)

`Tests/test_drive_scheduler.cpp` (gtest):

| 케이스 | 검증 |
|--------|------|
| `CadenceDecimation` | 카운팅 hook 등록 후 16박동 → 전류 16 / 속도 8 / 위치 4 호출 |
| `NullHooksSafe` | hook NULL이어도 매 박동 전류 ISR 정상(크래시 없음) |
| `OuterBeforeInnerOrder` | 한 박동에서 위치·속도 hook이 전류 ISR보다 먼저 실행 |
| `DtStabilityBoundary` | 62.5μs는 전류 적분 안정(유계), 과대 dt(예 5ms>τ/2)는 발산(전류 폭발) — Forward Euler 안정 경계 박제 |

`DtStabilityBoundary`는 `pmsmDqStep`을 직접 dt 스윕(안정 dt vs 과대 dt)으로 검증.

## 5. 범위 밖 (Out of Scope)

- 속도·위치 PI 제어기 본체 → `feat-cascade-loops`(hook 채움)
- RK4 승급(현재 불필요), 1-tick 지연 정밀 튜닝 → 필요 시 cascade에서
- ROS `/clock` lock-step → Phase 6
