# Cascade Loops — 속도·위치 캐스케이드 Design (feat-cascade-loops, Phase 5)

## 1. 개요 (Overview)

전류 루프(16kHz) 위에 **속도 루프(8kHz)·위치 루프(4kHz)** PI를 캐스케이드로 얹는다.
멀티레이트 토대(`DriveScheduler` hook)는 이미 준비됨 — 본 피처는 그 hook에 PI 본체를 연결한다.
`PID_Controller_t`(Control/pid) 재사용. 지령 흐름: **위치 → 속도지령 → 속도 → 전류지령(i_q) → 전류 → 전압**.

## 2. 설계 결정 (Decisions)

| 항목 | 결정 | 근거 |
|------|------|------|
| 제어기 | `PID_Controller_t` 재사용 (`PID_Step(target,feedback)`) | 기존 검증된 PI. 새 추상화 불필요. |
| 위치 루프 | P 주체(Ki=0 기본) → 속도 지령, 출력 한계=최대속도 | 위치는 적분기(1/s)라 P로 안정. 오버슈트 억제. |
| 속도 루프 | PI → 전류 지령 i_q, 출력 한계=최대전류 | 정상상태 오차 0. |
| 피드백 | 엔코더 `encoder_get_data`(θ,ω) | 이미 전류 ISR이 갱신. 외측 hook은 직전 틱 값 사용(표준 1-tick). |
| 루프 dt | 속도=2·기본박동(125μs), 위치=4·기본박동(250μs) | PID 적분 스케일 정확화(분주 반영). |
| 위치 | drive_core(포터블 C)에 캐스케이드 필드·hook 추가 | 드라이브 외측 루프 = 코어 제어. MCU 이식 대상. |

## 3. 컴포넌트 (Components)

### 3.1 (C, 변경) `APP/drive_core` — 캐스케이드 필드·hook 추가

```c
// DriveCore_t 추가 필드
PID_Controller_t pidSpeed;        // 속도 PI (출력=i_q 지령)
PID_Controller_t pidPosition;     // 위치 PI (출력=속도 지령)
float targetPositionRad;          // 위치 지령
float targetVelocityRadSec;       // 속도 지령(위치 루프 출력 또는 직접 지령)

void DriveCore_InitSpeedLoop(DriveCore_t*, float kp, float ki, float limitIqAmp, float loopTsSec);
void DriveCore_InitPositionLoop(DriveCore_t*, float kp, float ki, float limitVelRadSec, float loopTsSec);
void DriveCore_SetTargetVelocity(DriveCore_t*, float radSec);
void DriveCore_SetTargetPosition(DriveCore_t*, float rad);
void DriveCore_SpeedLoopHook(DriveCore_t*);     // 스케줄러 speedLoopHook
void DriveCore_PositionLoopHook(DriveCore_t*);  // 스케줄러 positionLoopHook
```

- `DriveCore_SpeedLoopHook`: `targetIqAmp = PID_Step(pidSpeed, targetVelocityRadSec, snapMechVelRadSec)`
- `DriveCore_PositionLoopHook`: `targetVelocityRadSec = PID_Step(pidPosition, targetPositionRad, snapMechAngleRad)`
- θ·ω는 `DriveCore_ReadSensors`가 박동당 1회 읽어 스냅샷에 저장한 값(재read 없음, 1-tick 지연 없음).

### 3.2 (C++, 변경) `sim/sim_bridge` — 캐스케이드 구성 API

```cpp
void configureSpeedLoop(float kp, float ki, float limitIqAmp);     // 속도 hook 등록
void configurePositionLoop(float kp, float ki, float limitVelRadSec); // 위치 hook 등록
void setTargetVelocity(double radSec);
void setTargetPosition(double rad);
```
loopTs는 `samplingTimeSec × divider`로 계산해 전달.

## 4. 검증 (TDD 계획 — RED→GREEN)

`Tests/test_cascade.cpp` (gtest, PmsmPlant 폐루프):

| 케이스 | 검증 |
|--------|------|
| `VelocityLoopTracksTarget` | 속도 루프만 + 목표 ω=20 → 정상상태 ω≈20 |
| `VelocityLoopRejectsLoad` | 부하 토크 인가에도 ω가 목표 부근 유지(적분기 보상) |
| `PositionLoopReachesTarget` | 위치+속도 캐스케이드 + 목표 θ=3rad → θ≈3 수렴 + ω≈0 정착 |
| `CurrentOnlyUnaffectedWhenNoCascade` | hook 미등록 시 기존 전류 전용 동작 불변 |

## 5. 범위 밖

- DS402 상태머신 → `feat-ds402-fsm`
- 디커플링 FF, 안티와인드업 고도화 → 후속 튜닝
- 마찰/중력 부하 모델 정교화 → 휴머노이드 단계
