# 모터 Plant 시뮬레이터 — 커리큘럼 & 구현 계획

> **목표**: 드라이브가 내보내는 실제 UVW 상전압을 입력으로 받아, 교체 가능한 모터 plant가 이를 적분하여 엔코더(θ, ω)와 상전류(i_u, i_v, i_w)를 출력하는 시뮬레이터를 만든다. 이를 통해 드라이브의 전류 제어·정류·위치/속도 루프를 ROS/RViz 환경에서 검증한다.
>
> **철학**: 탑다운으로 코드를 굴리되, 코드가 던지는 질문이 나오는 그 순간에만 이론을 핀포인트로 채운다. 책 한 권 통독 금지.
>
> **메인 트랙**: PMSM 정현파 FOC (SPMSM/IPMSM/AFPM을 파라미터로 포괄)
> **옵션 트랙**: BLDC 사다리꼴 역기전력 + 6-step

---

## 0. 전체 구조 한눈에

```
        ROS2 / RViz  (joint_states, TF → URDF 시각화)
                          ▲ θ, ω
                          │
        ┌─────────────────────────────────────────────┐
        │  Drive (검증 대상)                            │
        │  FOC: Clarke/Park → dq 전류제어 → SVPWM      │
        │  + DS402 상태머신, 위치/속도/전류 캐스케이드  │
        └─────────────────────────────────────────────┘
            │ v_u, v_v, v_w           ▲ i_u,i_v,i_w / θ,ω
            ▼ (상전압)                 │ (피드백)
        ┌─────────────────────────────────────────────┐
        │  IMotorPlant  (인터페이스 — 고정)            │
        │  ┌─────────┬─────────┬─────────┬──────────┐  │
        │  │ SPMSM   │ IPMSM   │ AFPM    │ BLDC     │  │
        │  │ (dq코어)│ (dq코어)│(dq+param)│(abc/사다리꼴)│
        │  └─────────┴─────────┴─────────┴──────────┘  │
        │  내부: UVW→Clarke→Park→dq적분→토크→기계적분  │
        └─────────────────────────────────────────────┘
```

**핵심 설계 원칙**: 드라이브는 `IMotorPlant` 인터페이스만 본다. 어떤 모터가 꽂혀도 드라이브 코드는 불변. plant 내부에서 Clarke/Park 변환을 숨겨 UVW로 입출력한다.

---

## 1. 인터페이스 계약 (제일 먼저 못 박을 것)

모든 모터 모델이 공유하는 경계. 이것부터 코드로 고정하고 시작한다.

| 항목 | 기호 | 단위 | 방향 |
|------|------|------|------|
| 3상 상전압 | v_u, v_v, v_w | V | 드라이브 → plant |
| DC 링크 전압 (옵션) | V_dc | V | 드라이브 → plant |
| 전기각/기계각 | θ_e, θ_m | rad | plant → 드라이브 |
| 기계 각속도 | ω_m | rad/s | plant → 드라이브 |
| 3상 상전류 | i_u, i_v, i_w | A | plant → 드라이브 |
| (옵션) 홀 신호 | H1,H2,H3 | bit | plant → 드라이브 |
| (옵션) 토크 | T | N·m | plant → 드라이브 |

**파라미터 집합**: R(상저항), L_d, L_q(dq축 인덕턴스), λ_m(영구자석 자속), P(극쌍수), J(관성), B(점성마찰), 기어비.

```cpp
struct PlantInput  { double v_u, v_v, v_w; double v_dc; };
struct PlantOutput { double theta_m, omega_m; double i_u, i_v, i_w; /*opt*/ double torque; };

class IMotorPlant {
public:
    virtual ~IMotorPlant() = default;
    virtual void   reset(const MotorParams&) = 0;
    virtual PlantOutput step(const PlantInput&, double dt) = 0;  // dt: 적분 스텝
    virtual void   setLoadTorque(double tau_load) = 0;          // 기구부/중력 부하
};
```

> 체크포인트 ✅ — 이 인터페이스가 BLDC/SPMSM/IPMSM/AFPM 전부를 입출력 변경 없이 수용할 수 있다고 확신되면 통과. 아니면 여기서 더 다듬는다.

---

## 1.5 언어 분리 & 이식성 정책 (★ 처음부터 지킬 것)

| 구성요소 | 언어 | 이유 |
|----------|------|------|
| **drive 코어** (FOC, dq PI, SVPWM, DS402) | **C** | 나중에 실제 MCU 펌웨어로 이식. 시뮬에서 검증한 그 소스가 그대로 타깃으로 가야 의미가 있음. |
| **motor plant** (모터 모델들) | **C++** | MCU에 안 올라감. 다형성(`IMotorPlant`)으로 모델 교체가 핵심이라 상속/템플릿이 깔끔. |
| **ROS2 노드 래퍼** | **C++** | rclcpp가 C++. C 코어를 `extern "C"`로 감싸는 얇은 껍데기. |

**드라이브를 "이식 가능한 C"로 짜는 5원칙**

1. **HAL/포트 계층으로 하드웨어 격리** — 코어 로직은 ADC/PWM/타이머를 직접 안 만짐. 함수 포인터(`DrivePort`) 뒤로 숨김. 시뮬에선 port가 ROS 토픽에, MCU에선 같은 port가 ADC/PWM 레지스터에 연결. **코어 C 코드는 불변.**
   ```c
   typedef struct {
       void  (*read_phase_currents)(float* iu, float* iv, float* iw);
       void  (*read_encoder)(float* theta, float* omega);
       void  (*write_pwm_duty)(float du, float dv, float dw);
       float (*get_vdc)(void);
   } DrivePort;
   void foc_isr_handler(DriveCore* core, const DrivePort* port);  /* 주기 호출 */
   ```
2. **동적 할당 금지** — malloc/free 안 씀. 모든 상태는 정적 구조체/스택. (힙 단편화·비결정 지연 → 실시간 제어 금기)
3. **float로 통일** — 타깃 MCU(STM32 G4/F4, TI C2000)는 단정밀도 FPU. `double`은 SW 에뮬로 수십 배 느림. 드라이브 C 코드는 `float`. (plant C++는 정밀도 위해 double 허용)
4. **표준 C, 확장/OS 의존 자제** — C99/C11 범위. 코어에 pthread·제어 루프 내 printf 금지. 로깅도 port 콜백으로 분리(시뮬=ROS 로그, MCU=UART/SWO).
5. **ISR 모양의 고정 주기 함수** — 16kHz 전류 루프를 "주기적으로 불리는 한 함수"로. 시뮬에선 lock-step 가상시간이, MCU에선 PWM 타이머 ISR이 같은 함수를 호출. 시그니처 동일 → 이식은 "호출하는 쪽만 교체".

**구조**
```
   drive (순수 C, 이식 대상)
   ├─ core: FOC/dq PI/SVPWM/DS402   ← 하드웨어 모름, float, no malloc
   └─ DrivePort (인터페이스)
        ▲ 시뮬 구현(ROS 토픽)   ▲ MCU 구현(ADC/PWM 레지스터)  ← 나중에
   ┌── ROS2 C++ 래퍼 (drive_node) ──┐
   │  extern "C" { #include "drive_core.h" }
   │  port 콜백 → 토픽 연결, foc_isr_handler를 sim tick에서 호출
   └────────────────────────────────┘
```

**이식성 리트머스 시험**: C 코어가 **ROS 없이 독립 컴파일·단위테스트(munit)** 통과해야 함. ROS/C++ 의존성이 코어에 새어들면 그 시점에 이식성이 깨진 것. 빌드를 분리해 이 경계를 강제한다.

---

## 2. 학습 트랙 — 코드가 던지는 질문 순서대로

각 모듈은 "왜 지금 이걸 배우나(트리거)" → "무엇을(범위)" → "검색어/자료" → "검증" 형식.

### M1. 좌표 변환 (Clarke / Park)
- **트리거**: UVW를 입력으로 받는 순간, 내부 dq 코어로 넘기려면 변환이 필요해진다.
- **범위**: abc→αβ (Clarke), αβ→dq (Park, θ_e 사용), 그리고 역변환. 2×3 / 2×2 행렬 곱 몇 개.
- **함정**: amplitude-invariant vs power-invariant 컨벤션. 하나 정하고 끝까지 통일. (여기서 토크 스케일이 틀어지는 버그가 흔함)
- **검색어**: `Clarke Park transform equations`, `amplitude invariant vs power invariant Clarke`
- **검증**: 균형 3상 정현파를 넣으면 dq가 상수(DC)로 나와야 한다. 안 나오면 변환 또는 각도 부호 오류.
- **분량**: 1~2시간.

### M2. PMSM dq 동역학 (메인 코어)
- **트리거**: dq 좌표에서 전류를 적분해야 출력을 만들 수 있다.
- **범위**: 아래 세 식.
  ```
  v_d = R·i_d + L_d·di_d/dt − ω_e·L_q·i_q
  v_q = R·i_q + L_q·di_q/dt + ω_e·(L_d·i_d + λ_m)
  T   = (3/2)·P·[ λ_m·i_q + (L_d − L_q)·i_d·i_q ]
  ```
  - di_d/dt, di_q/dt에 대해 풀어서 상태식으로.
  - speed coupling 항(ω_e·L·i)이 DC엔 없던 부분 — d축과 q축을 묶는다.
  - 릴럭턴스 토크 (L_d−L_q)i_d i_q: SPMSM은 0, IPMSM은 살아있음.
- **검색어**: `PMSM dq model state space`, `PMSM voltage equations dq frame`
- **자료**: Brian Douglas 영상(직관) + 필요시 한 챕터만. 통독 금지.
- **검증**: i_d=0, i_q 일정 주입 시 T = (3/2)P·λ_m·i_q 상수가 나오는지.
- **분량**: 2~3시간.

### M3. 기계 동역학 + 부하
- **트리거**: 토크가 나왔으니 회전자를 움직여야 한다.
- **범위**:
  ```
  J·dω_m/dt = T − B·ω_m − τ_load
  dθ_m/dt   = ω_m
  θ_e = P · θ_m      (전기각-기계각 관계, Park에 다시 피드백)
  ```
  - τ_load: 1차 버전 0 또는 상수. 이후 휴머노이드 구동 모듈이면 중력 부하(자세 의존)·기어비 반영.
- **검색어**: `motor mechanical equation of motion inertia friction`
- **검증**: 일정 토크 → 선형 가속(마찰 무시 시) → 정상상태 속도 수렴.
- **분량**: 1시간.

### M4. 이산 적분 & 타이밍 (★ 가장 버그가 몰리는 곳)
- **트리거**: M2/M3 미분식을 코드로 옮기는 순간 "Δt를 뭘로?"가 강제된다.
- **범위**:
  - Forward Euler부터: `x[k+1] = x[k] + dt·f(x[k])`
  - 안정성: 제일 빠른 시정수(전기 L/R ≈ ms)의 **1/10 이하**로 dt. 전기 시정수가 짧아 plant tick이 PWM 주파수급(수~수십 kHz)이어야 함.
  - 불안정하면 RK4로 승급 (4줄짜리).
  - 멀티레이트: plant tick > 전류루프 > 속도루프 > 위치루프, 카운터 데시메이션 (RTOS 주기 태스크와 동일 패턴).
  - 단위 일관성(초 vs ms 통일), 적분 순서(측정→제어→적분 vs 반대)로 생기는 1-tick 지연.
- **검색어**: `forward euler stability step size`, `RK4 ODE`, `cascade control loop rate selection`, `multirate sampling control`
- **자료**: Åström & Murray "Feedback Systems"(무료 PDF)의 sampling/discretization 섹션만.
- **검증**: dt를 일부러 키워 ω(t)가 톱니→발산하는 임계점을 직접 관찰. 시정수와의 관계 체화.
- **분량**: 2~3시간.

### M5. (옵션) BLDC 사다리꼴 + 6-step
- **트리거**: 드라이브가 정현파 FOC가 아니라 6-step 정류를 검증할 때만.
- **범위**: 사다리꼴 역기전력 함수 e(θ_e), 홀센서 모델, 6-step 스위칭. dq가 아니라 abc에서 역기전력 프로파일로 직접.
- **검색어**: `BLDC trapezoidal back-EMF model`, `six-step commutation hall sensor`
- **검증**: 홀 신호 60° 간격, 역기전력 사다리꼴 파형 확인.
- **분량**: 정현파 끝낸 뒤 별도 2~3시간.

---

## 3. 구현 단계 — 전기→기계 순으로 한 겹씩

> 한 번에 다 굴리면 디버깅이 지옥. 반드시 안쪽부터 닫는다.

### Phase 0 — 스캐폴딩
- [ ] 리포 구조, 빌드(CMake), 단위 정책 문서화(SI, rad, 초)
- [ ] **빌드 분리**: drive 코어(C, ROS 비의존) / plant(C++) / ROS2 노드(C++) 별도 타깃
- [ ] `IMotorPlant` 인터페이스(C++) + `MotorParams` 구조체
- [ ] `DrivePort` 인터페이스(C) — 드라이브 코어의 하드웨어 격리 경계
- [ ] 시뮬레이션 루프 골격(고정 dt 틱) + 데이터 로깅(CSV)
- [ ] 플롯 스크립트(Python/matplotlib)로 i_d,i_q,θ,ω 즉시 그리기
- [ ] **TDD**: plant 변환/적분은 CppUTest, drive C 코어는 munit으로 분리 테스트

### Phase 1 — 변환 계층 검증 (M1)
- [ ] Clarke/Park + 역변환 구현
- [ ] **테스트**: 균형 3상 정현파 → dq 상수 / 왕복 변환 후 원복(round-trip)
- [ ] 회전자 고정(θ_e 고정)에서 UVW DC 인가 → i_dq 방향 맞는지

### Phase 2 — 전기 동역학 (M2 + M4)
- [ ] PMSM dq 전류 적분(Forward Euler)
- [ ] ω=0 강제(회전자 클램프) 상태에서 step 전압 → i_dq 1차 응답(전기 시정수 L/R) 확인
- [ ] dt 스윕으로 안정성 경계 관찰 → 적절 tick 확정

### Phase 3 — 전기-기계 커플링 (M3)
- [ ] 토크식 + 기계 적분 결합, θ_e = P·θ_m 피드백 연결
- [ ] i_q 주입 → 가속 → 정상상태 속도
- [ ] **여기서 speed coupling(ω_e·L·i) 부호 버그가 드러난다** — i_d, i_q 결합 거동 점검

### Phase 4 — 모델 다형성
- [ ] SPMSM(L_d=L_q) 먼저 → IPMSM(L_d≠L_q, 릴럭턴스 토크) → AFPM(파라미터만 교체)
- [ ] 같은 드라이브 코드로 모델 교체해도 동작하는지(인터페이스 계약 검증)
- [ ] (옵션) BLDC 모델 추가(M5)

### Phase 5 — 드라이브 결합
- [ ] drive 코어를 **순수 C**로, HAL/`DrivePort` 인터페이스 뒤에 하드웨어 격리
- [ ] 실제 FOC(Clarke/Park/SVPWM) 또는 6-step을 plant에 물려 풀 루프
- [ ] 전류 루프 → 속도 루프 → 위치 루프 순으로 닫으며 멀티레이트 적용
- [ ] DS402/CiA402 상태머신 얹기 (신엽님 강점 영역)
- [ ] 이식성 5원칙 점검: no malloc / float 통일 / 표준 C / ISR 모양 함수 / port 격리
- [ ] C 코어가 ROS 없이 독립 빌드 + munit 단위테스트 통과 (이식성 리트머스)

### Phase 6 — ROS2 노드 분리 & 가상시간 통합

**노드 경계 (real world와 일치)**
```
   ┌─────────────────────────────┐         ┌──────────────────────────┐
   │  drive_node                 │  UVW    │  motor_plant_node        │
   │  FOC → SVPWM → 인버터       │ ──────▶ │  dq 적분 → 토크          │
   │  (DC 링크는 이 노드 내부)   │ ◀────── │  → 기계 적분             │
   │  16kHz 전류루프 (내부 틱)   │ i,θ,ω   │  (내부 서브스텝 적분)    │
   └─────────────────────────────┘         └──────────────────────────┘
```
- DC 링크는 drive_node 내부 상태. 모터로는 UVW 상전압만 전달(real world 일치).
- 16kHz 전류 루프는 **토픽이 아니라 노드 내부 가상 틱**으로 돈다.

**시간 모델 — 방식 A: lock-step 가상시간 (확정)**
- 두 개의 시간을 분리: 가상시간(sim time, 적분 dt가 쓰는 시간) vs 벽시계(실제 계산 소요).
- 코드는 매 스텝 `dt = 62.5μs`(=16kHz)로 적분하지만, 실제 계산이 얼마나 걸리든 무관. 모델은 "방금 62.5μs 흘렀다"고 믿는다.
- `/clock` 토픽 + 모든 노드 `use_sim_time=true`. 클럭 발행자가 가상시간을 전진시키면 drive_node·motor_plant_node가 한 스텝씩 손잡고 전진(lock-step).
- **장점**: 완전 결정론적(N번 돌려도 동일) → 발산 시 통신 탓 배제, 무조건 모델/수치 문제. 벽시계 속도와 무관하게 빠르게/느리게 돌려도 결과 불변.
- **한계**: "실제 62.5μs 벽시계 안에 연산이 들어가나(연산시간 예산)"는 답 못 줌 → 그건 타깃 MCU 사이클 카운트로 별도 검증.

**통신 주기 vs 적분 주기 분리**
- 16kHz를 DDS 토픽으로 주고받지 않는다(지터로 깨짐).
- plant 적분이 전기 시정수상 더 촘촘해야 하면 motor_plant_node 내부에서 한 틱을 2~4 서브스텝으로 쪼개 적분(plant만 32~64kHz) 또는 RK4 승급. 전류루프 16kHz는 유지.

**토픽 설계 (시작점)**
```
drive_node ──/motor/phase_voltage (v_u,v_v,v_w)──▶ motor_plant_node
motor_plant_node ──/motor/phase_current (i_u,i_v,i_w)──▶ drive_node
motor_plant_node ──/motor/encoder (θ_m, ω_m)──▶ drive_node
motor_plant_node ──/joint_states──▶ RViz
```
- 고정밀 피드백 정합 필요 시 커스텀 msg로 i/θ/ω를 한 메시지+공통 타임스탬프로 묶기.
- **bag 기록 시 고주파 신호 토픽 / 저주파 상태 토픽을 분리** → 나중에 무거운 고주파만 선택적으로 로드.

**시각화 — 오실로스코프식 파형 (real-time 불필요, 추세만)**
- 역할 분담: **RViz = 3D 로봇 모션(URDF)**, **PlotJuggler/rqt_plot = 신호 파형**. RViz는 파형 도구 아님.
- 권장 흐름(방식 A와 궁합): 관심 토픽(UVW, i_uvw, i_dq, θ, ω, torque) 전부 **rosbag2로 기록 → PlotJuggler/matplotlib로 오프라인 분석**. 16kHz로 촘촘히 찍힌 파형을 끝나고 느긋하게 확대(오실로스코프 트리거처럼).
- PlotJuggler: 다중 신호 겹쳐보기, 줌/팬, 커서, XY 플롯(i_d vs i_q 궤적). ROS 시계열 표준 뷰어.
- rqt_plot: 가볍게 즉석 확인용.
- 정밀 플롯/논문 그림: Python(rosbag2 read + matplotlib), 신엽님 기존 plant 검증 흐름과 동일.

**구현 체크리스트**
- [ ] `/clock` 발행 + 전 노드 `use_sim_time=true`로 lock-step 가상시간 확립
- [ ] drive_node / motor_plant_node 분리, UVW·피드백 토픽 연결
- [ ] 16kHz 전류루프를 drive_node 내부 틱으로, plant 적분 서브스텝 결정
- [ ] θ_m → joint_states 퍼블리시, URDF가 RViz에서 움직이는지
- [ ] 관심 토픽 rosbag2 기록(고주파/저주파 토픽 분리) → PlotJuggler로 UVW 파형 확인
- [ ] DAL로 plant를 MockDrive 뒤로 격리 → 후일 RealDrive 교체 자리 확보
- [ ] (차후) 접촉/지면반력 필요해지면 Gazebo 결합

---

## 4. 검증 채점표 (각 단계 "물리적으로 말이 되는가")

| 단계 | 봐야 할 그래프 | 정상 신호 |
|------|----------------|-----------|
| 변환 | dq(정현파 입력 시) | 상수(DC)로 평평 |
| 전기 | i_q step 응답 | 1차 지수 상승, 시정수 ≈ L/R |
| 토크 | T vs i_q | 비례, 기울기 (3/2)P·λ_m |
| 기계 | ω(t) | 지수 수렴 / 일정토크 시 선형가속 |
| 안정성 | dt 키울 때 ω(t) | 임계 dt에서 톱니→발산 |
| 커플링 | i_d, i_q 동시 | speed coupling 항이 물리적으로 정합 |
| 다형성 | 모델 교체 | 드라이브 코드 불변, 거동만 변화 |
| 16kHz 루프 | bag→PlotJuggler로 UVW/i_dq | 62.5μs 간격 파형, 전류 PI 추종, 발산 없음 |

---

## 5. 시간 가늠 (순수 이론 학습분)

| 구간 | 이론 | 비고 |
|------|------|------|
| M1 변환 | 1~2h | 행렬 몇 개 |
| M2 dq 코어 | 2~3h | 메인 |
| M3 기계 | 1h | 익숙한 영역 |
| M4 이산/타이밍 | 2~3h | 임베디드 경험 전이 |
| M5 BLDC(옵션) | 2~3h | 필요시 |

순수 이론은 합쳐 **1.5~2일** 분량. 나머지는 전부 코드 짜다 막혀 채우는 식 → 탑다운 철학과 정합.

---

## 6. 첫 주 권장 실행 순서

1. **Day 1**: Phase 0 스캐폴딩 + M1 변환 학습/구현 → round-trip 테스트 통과
2. **Day 2**: M2 dq 학습 + Phase 2(회전자 클램프 전기 응답) → i_dq 1차 응답 확인
3. **Day 3**: M4 이산/타이밍 + dt 스윕으로 안정성 경계 체득
4. **Day 4**: M3 + Phase 3 커플링 → 가속 거동, speed coupling 검증
5. **Day 5**: Phase 4 SPMSM→IPMSM→AFPM 다형성, 드라이브 결합 준비

> 막히는 지점이 곧 다음에 배울 이론을 정확히 지목한다. 그 신호를 따라가면 된다.
