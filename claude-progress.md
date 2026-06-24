# claude-progress.md — sinaxis-proto 진척 로그

> **이 파일의 역할**: 세션 간 연속성을 위한 핸드오프 로그. **매 세션이 끝날 때 갱신**하고, **새 세션은 작업 전 먼저 읽는다.** 컨텍스트 리셋 시 유실을 막는다.
>
> **새 세션 시작 절차**: ① 이 파일을 읽는다 → ② `./init.sh`로 빌드/테스트 통과 확인 → ③ `feature_list.json`에서 `in_progress`(항상 하나) 피처와 의존성을 확인 → ④ 작업 시작.

---

## 1. 진행률 요약

- **전체 진행률**: 기반 드라이브 코어 완료(7개 모듈), ROS2 모터 plant 시뮬레이션 트랙 착수 직전.
- **빌드 상태**: ✅ 빌드 가능 / `drive_core`(C, `APP/drive_core.c`+`drive_scheduler.c`) + `motor_plant`(C++ INTERFACE) + `sim_runner`(C++ 16kHz 멀티레이트 폐루프) + 18개 테스트 타깃 전원 통과 (`ctest` 100 케이스).
- **현재 단계**: **Phase 5 FOC 풀루프 결선(`feat-drive-core-c`) 완료**. done에 `drive-core-c` 추가. **순서 변경: 캐스케이드(`feat-cascade-loops`)보다 먼저 `feat-discrete-timing`(M4, Phase 2)을 `in_progress`로** — 캐스케이드가 전제하는 멀티레이트 데시메이션 토대를 먼저 깐다(의존성 이미 충족). **BLDC(옵션)는 건너뜀**(유일하게 새 물리 필요 — 추후). **`DrivePort` 폐기**. plant/ 파일 정책: 역할별 분리, 모델은 `motor_presets.hpp` 프리셋만. **출력단은 게이트드라이버 `writeDuty` seam 경유 확정**(입력단은 CurrentController 순수함수 직접 주입).

### 완료된 기반 (drive core, status=done)
- [x] NVM DAL — CRC-16/32 무결성 (`feat-nvm-dal`)
- [x] VDC DAL — OVP/UVP 진단 (`feat-vdc-dal`)
- [x] TEMP DAL — NTC 비선형 + OTP/UTP (`feat-temp-dal`)
- [x] Encoder DAL — 싱글턴/멀티턴/결합형 (`feat-encoder-dal`)
- [x] Gate Driver DAL — PWM 듀티 출력 (`feat-gatedriver-dal`)
- [x] Current DAL — 3상 전류 취득 (`feat-current-dal`)
- [x] FOC Current Controller — Clarke→Park→dq PI→SVPWM (`feat-current-controller`)

### ROS2 시뮬레이션 트랙 (status=todo, 상세는 feature_list.json)
- [x] **Phase 0** 스캐폴딩: [x] 빌드 3분할 / [x] IMotorPlant / [x] 출력단 PWM seam(게이트드라이버 통합, DrivePort 폐기) / [x] 시뮬 루프 골격(틱 루프+CSV+더미 플랜트+플롯)
- [x] **Phase 1** 변환 계층: plant 내부 UVW↔dq(double, amplitude-invariant, 코어 일치) + round-trip 검증
- [x] **Phase 2** 전기 동역학: [x] PMSM dq 코어(전류 적분+토크, 1차응답 검증) / [x] 이산·멀티레이트 타이밍(M4, `feat-discrete-timing` — 62.5μs 박동+÷2/÷4 데시메이션, dt 안정경계)
- [x] **Phase 3** 기계 동역학 + 전기-기계 커플링 (mechanicalStep + 전기각, 1차응답 검증)
- [x] **Phase 4** 모델 다형성: [x] SPMSM → [x] IPMSM(릴럭턴스) → [x] AFPM (모두 파라미터=다형성) / BLDC는 옵션·건너뜀
- [~] **Phase 5** 드라이브 결합: [x] 순수 C 코어 ↔ plant FOC 풀루프(모든 DAL 경유, `feat-drive-core-c`) / [x] 캐스케이드 속도·위치(`feat-cascade-loops`) / [x] 런타임 모드 전환(`feat-mode-switching`) / [x] DS402 상태머신(`feat-ds402-fsm`) / [ ] 이식성 리트머스(`feat-portability-litmus`)
- [ ] **Phase 6** ROS2 노드: lock-step /clock + drive_node/plant_node + 토픽 + RViz + rosbag/PlotJuggler

> 전체 설계·이론 커리큘럼: `docs/motor_plant_sim_plan.md` 참조.

---

## 2. 세션 작업 이력 (Handoff Logs)

### 세션: 2026-06-24 (feat-ds402-fsm — CiA 402 전원/구동 상태머신)
- **설계**(`docs/Design/ds402-fsm.md`): CiA402 8-상태(Not Ready→Switch On Disabled→Ready→Switched On→Operation Enabled, +Quick Stop/Fault). Controlword(0x6040) 비트마스크 디코드 + Statusword(0x6041) 인코딩. 게이트는 Operation Enabled(+RAMP Quick Stop)에서만 ON.
- **모듈**(`APP/drive_ds402.{h,c}`, 순수 C·DriveCore 비의존): 추상 입력(Ds402Inputs_t{faultPresent, quickStopComplete})만 주입. `Ds402_Init/SetControlword/Update/Statusword/PowerStageEnabled/QuickStopActive`. Quick Stop 옵션=감속후정지(기본)+즉시차단, `quickStopOption` 확장여지. Fault Reset=bit7 상승에지+고장해소 조건.
- **글루**(`drive_app`): Ds402_t 보유. `DriveApp_SetControlword/GetStatusword/SetModeOfOperation`(0x6060 1/3/4→POSITION/VELOCITY/CURRENT, 0x6061 display). `DriveApp_BackgroundStep`=보호·정지 이벤트 주입→FSM→GateDriver Enable/Disable + Quick Stop 시 속도0 감속. `DriveCore_CurrentControl`이 `isGateEnabled` 존중(OFF=중립듀티 0.5+전류/외측 PI 리셋, windup방지). SimBridge 인버터 seam은 이미 isGateEnabled 게이팅(상전압 0=coast).
- **노드**: `sinaxis_node`가 미니 마스터로 Statusword 보고 Controlword(0x06→0x07→0x0F) 발행 → Operation Enabled 자동진입. setModeOfOperation 사용. onBackgroundTick 순서=시퀀서→backgroundStep(게이트 결정)→ISR 320배치→publish.
- **검증**: RED 확인(FSM 게이트권한 무력화→통합테스트 실패)→복원→GREEN. Tests/test_ds402.cpp 8(부팅 자동천이·시동시퀀스+Statusword·Disable Voltage·Quick Stop RAMP/DISABLE·Fault 진입·리셋·PowerStageEnabled 게이팅·모드매핑) + test_cascade.cpp 통합1(시동시퀀스 완료해야 구동). ctest **115/115**(106→115, 회귀0). ROS 노드 velocity **20.01** 추종(시동시퀀스 경유 enable).
- **다음**: `feat-portability-litmus`(C 코어 ROS 비의존 독립빌드) 또는 Quick Stop 감속 프로파일 정교화. in_progress 비어있음(다음 피처 선택 필요).

### 세션: 2026-06-24 (feat-mode-switching — 런타임 모드 전환, 무충격)
- **배경**: 사용자 질문 "속도모드로 돌다가 멈추고 위치모드로 전환은 어떻게?" → 기존 구조는 모드가 "훅 NULL 여부"로 암묵 결정되어 런타임 전환 불가(루프 선택·ISR 레이스·적분기 windup 3문제). DS402 *Modes of Operation* 최소 선행 구현(A안)으로 처리.
- **설계**(`docs/Design/mode-switching.md`): 명시적 `DriveMode_t`(CURRENT/VELOCITY/POSITION) + `mode` 필드. 스케줄러가 mode로 외측 루프 게이팅(분주+훅NULL+mode AND). `DriveCore_SetMode`=무충격: 새 모드 활성 외측 루프 적분기 리셋 + 목표를 현재 측정 스냅샷으로 씨딩(오차0) + **mode 쓰기 최후(ISR 원자성)**. 정책=무조건 전환+씨딩(정지 후 전환은 권장 절차, 추후 DS402 담당).
- **구현**: `drive_core.{h,c}`(enum/필드/SetMode, Init 기본=CURRENT) · `drive_scheduler.c`(mode 게이팅) · `drive_app.{h,c}`(DriveApp_SetMode) · `sim_bridge.hpp`(setMode) · `sinaxis_node.cpp`(configure→setMode→setTarget). **주의: 기본 mode=CURRENT라 기존 cascade/scheduler 테스트가 암묵 모드에 의존 → setMode/core.mode 명시 추가(필연 수정).**
- **검증**: RED 확인(게이팅 무력화 시 CURRENT/VELOCITY 게이팅 테스트 실패)→복원→GREEN. Tests/test_drive_scheduler.cpp **+6케이스**(3모드 게이팅·적분기 리셋·측정값 씨딩·정지후전환 토크무점프). ctest **106/106**(100→106, 회귀0). ROS `sinaxis_node` 클린 빌드.
- **다음**: `feat-ds402-fsm`(in_progress) — 정지확인→모드변경 절차를 상태머신(Switch On Disabled→…→Operation Enabled)으로. SetMode가 그 위에 얹힐 토대.

### 세션: 2026-06-18 (DriveApp — 시뮬/MCU 공유 펌웨어 구조 + ROS 시각화)
- **ROS 시각화 데모**: `ros/`(URDF=Dynamixel-Q 풍 세로형→받침대에 세움, 노드=SimBridge+PmsmPlant→/joint_states, launch+rviz). 단독 CMake(colcon 불필요). 3모드(current/velocity/position) RViz 확인. **RViz 검증법 확립**: Xvfb 헤드리스 렌더+PIL 픽셀 측정(`/tmp/cap.sh`). RViz 조명 한계(정면 평면만 색 선명, 곡면·윗면 어둠) 정량 확인 → 검정 본체+TF축 회전표시로 마무리.
- **DriveApp 펌웨어 계층 추가**(`APP/drive_app.{h,c}`, 포터블 C): MCU main과 동형 구조. ① `DriveApp_Init(bindDrivers, gains…)` 드라이버 등록+초기화 / ② `DriveApp_BackgroundStep` 백그라운드 슈퍼루프 / ③ `DriveApp_OnAdcEoc` = PWM동기 ADC-EOC ISR(센서 snap→위치→속도→토크). 드라이버 바인딩만 플랫폼별(시뮬=`simBindDrivers`(mock), MCU=HAL).
- **SimBridge 리팩터**: DriveCore/scheduler 직접보유 → `DriveApp_t` 사용. "ADC/모터 하드웨어 대역"으로 명확화(plant→raw주입=ADC, DriveApp_OnAdcEoc, 듀티→상전압=인버터). `sinaxis_node`도 init→백그라운드루프→가상 ADC-EOC 배치 구조로 재작성.
- **검증**: ctest **100/100**, ROS 노드 velocity 12.01 추종. MCU 포팅 시 `platform/<target>/`에 HAL bind + 같은 DriveApp 호출만 추가하면 됨.

### 결정 확정 (아키텍처) — 2026-06-18
- **① ISR 구조 = (A) 스케줄러 + hook 유지**: `DriveScheduler_Tick`이 `DriveCore_ReadSensors → 위치/속도 hook(데시메이션) → DriveCore_CurrentControl` 오케스트레이션. 평평한 ISR(B)로 안 감. 이유: 외측 루프/모드 교체·재구성 용이, 단계별 테스트. (현재 코드가 이미 이 형태 — 변경 없음)
- **② 이식성 = (2-유지) 포터블 C 유지**: drive_core는 C·float·DAL 함수포인터 경계 유지. "시뮬 우선"의 의미 = **DAL 경계까지만 구현, HAL/레지스터/사이클예산 등 MCU 전용 작업은 나중에**. 시뮬은 경계를 mock으로 채우고 MCU는 추후 HAL로 교체(코어 불변). (현재 이미 이 형태 — 변경 없음)

### 세션: 2026-06-17 (리팩터 — 센서 1회 읽기/스냅샷 공유, 스케줄러 유지)
- **사용자 피드백 반영(메모리 isr-read-sensors-once-shared-snapshot)**: 센서를 박동당 **1회만** 읽어 스냅샷에 저장하고 그 스텝의 모든 루프(전류·속도·위치)가 공유. 외측 hook이 `encoder_get_data`를 재호출하거나 직전 틱 센서를 쓰던(1-tick 지연) 구조 제거. **DriveScheduler는 유지**(사용자 요청).
- **drive_core 분리**: `DriveCore_CurrentIsr` → `DriveCore_ReadSensors`(센서→`snap*` 필드 + 보호) + `DriveCore_CurrentControl`(스냅샷→FOC→듀티). 외측 hook(`SpeedLoopHook`/`PositionLoopHook`)은 `snapMechVelRadSec`/`snapMechAngleRad` 사용. `DriveScheduler_Tick` 순서 = ReadSensors → 위치/속도 hook(데시메이션) → CurrentControl.
- **Q2 오해 해소**: 위치·속도 제어 로직은 처음부터 drive_core(포터블 C) 한 벌만 — SimBridge는 게인 설정+hook 등록(배선)만, 제어 재구현 아님.
- **검증**: 전체 `ctest` **100/100**(회귀0). sim_runner·cascade 동작 동일. 설계 문서(discrete-timing·cascade-loops) 갱신.

### 세션: 2026-06-17 (feat-cascade-loops 완료 — 속도·위치 캐스케이드)
- **캐스케이드 완료**: 멀티레이트 스케줄러 hook에 외측 PI 연결. `PID_Controller_t`(Control/pid) 재사용. 지령 흐름 위치→속도지령→속도→전류지령(i_q)→전류.
- **drive_core 추가(포터블 C)**: `DriveCore_SpeedLoopHook`(ω 피드백→i_q 지령, 8kHz)·`DriveCore_PositionLoopHook`(θ 피드백→속도 지령, 4kHz) + `InitSpeed/PositionLoop`·`SetTargetVelocity/Position`. 루프 dt=기본박동×분주(속도 125μs, 위치 250μs). 위치는 P 주체(Ki=0), 속도는 PI.
- **SimBridge**: `configureSpeedLoop`/`configurePositionLoop`(hook 등록+게인) + `setTargetVelocity/Position`.
- **검증(증거)**: RED→GREEN. `Tests/test_cascade.cpp` 3케이스: 속도 ω=20 추종(±1), 부하 0.1N·m 외란 억제(적분 보상, ±1.5), 위치 3rad 수렴(±0.1)+ω→0 정착(±0.5). 게인(속도 Kp=0.05/Ki=5/한계5A, 위치 Kp=20/P주체/한계50rad/s) 1회 GREEN. 전체 `ctest` **100/100**(97→100, 회귀0). 설계: `docs/Design/cascade-loops.md`.
- **다음 태스크**: Phase 5 잔여 — **[`feat-ds402-fsm`]**(in_progress) DS402/CiA402 상태머신(APP/fsm·od 골격 활용) 또는 **[`feat-portability-litmus`]**(C 코어 ROS 비의존 독립빌드 — drive_core는 이미 순수 C라 형식화만). BLDC(옵션)는 건너뜀.

### 세션: 2026-06-17 (feat-discrete-timing 완료 — 멀티레이트 스케줄러 M4)
- **멀티레이트 스케줄러 완료**: 사용자 사양(1kHz 대역폭, ADC 16kHz) 반영. `APP/drive_scheduler.{h,c}`(C): **62.5μs 기본 박동** + ÷2(속도 8kHz)/÷4(위치 4kHz) 카운터 데시메이션. 외측 루프는 hook 함수포인터(NULL 허용) — `feat-cascade-loops`가 채움. 실행 순서 위치→속도→전류 ISR(표준 캐스케이드). `DriveScheduler_Tick`이 곧 MCU ADC ISR의 시뮬 대응물.
- **SimBridge 통합**: `DriveScheduler_Tick` 경유로 구동, 기본 박동 62.5μs로 정렬(sim_runner·테스트 Ts·dt=62.5e-6, 스텝수 ×1.6).
- **서브스텝 불필요 확정**: 전기 시정수 L/R=10ms ≫ 62.5μs(1/160) → 단일 Euler 안정. plant 서브스텝 안 만듦(over-engineering 회피).
- **검증(증거)**: RED→GREEN. `Tests/test_drive_scheduler.cpp` 4케이스: 케이던스(16박동→전류16/속도8/위치4), NULL hook 안전, 위치<속도 외측순서, **dt 안정경계**(62.5μs 1A 수렴 vs 30ms>2L/R=20ms 발산). 전체 `ctest` **97/97**(93→97, 회귀0). sim_runner 16kHz 3200틱 end-to-end 정상. 설계: `docs/Design/discrete-timing.md`.
- **다음 태스크**: **[`feat-cascade-loops`]**(in_progress, Phase 5) 속도·위치 PI 제어기 본체를 스케줄러 hook(`speedLoopHook`/`positionLoopHook`)에 연결. 위치(4kHz)→속도 지령, 속도(8kHz)→전류 지령(`DriveCore.targetIqAmp`). 외측 루프는 엔코더 θ/ω 피드백 사용.

### 세션: 2026-06-17 (feat-drive-core-c 재오픈·충실 보강 — 모든 DAL 경유 FOC 루프)
- **모든 DAL 경유 충실 결선 완료**: 사용자 지적("시뮬도 모든 DAL 경유, 입력단 우회 금지" — 메모리 sim-must-use-all-dals)에 따라 입력단(전류·엔코더)을 DAL 정식 경유로 재배선. **목적**: sim mock을 그대로 MCU HAL로 교체하는 그림이 전 채널에서 성립.
- **신규 구조 (C 코어 + C++ 브리지 분리)**:
  - `APP/drive_core.{h,c}`(순수 C ISR, = 미래 main): `DriveCore_CurrentIsr`가 전류×3·엔코더·VDC·온도·게이트드라이버 DAL을 모두 경유. 보호(OVP/UVP/OTP/UTP/OSP)→`GateDriver_Disable`. 정책설정=`DriveCore_Init`, 하드웨어 함수포인터 바인딩=외부.
  - `sim/sim_bridge.{hpp,cpp}`(C++ SimulationBridge): plant 물리량→raw 센서 역변환 주입(`Mock_*_SetRawAdc`)→`DriveCore_CurrentIsr`→캡처 듀티→상전압→plant. `FocDrive` 대체.
  - `mocks/mock_current` **3채널 확장**: `Mock_Current_SetRawAdc(channel, raw)`, 채널=`pInstance` 인덱스. (기존 `current_test` 갱신)
- **제거**: `sim/foc_drive.{hpp,cpp}`·`Tests/test_foc_drive.cpp`·`foc_drive_test` 타깃·`docs/Design/drive-core-c.md`(전부 FocDrive 자료).
- **결정 확정**: A=`APP/drive_core`(하위폴더 없음), B=sim_bridge 대체, C=feat-drive-core-c 재오픈, D=`SetRawAdc(ch,raw)`. NVM DAL은 모터구동 무관 → application 단계 보류.
- **검증(증거)**: RED→GREEN. `Tests/test_sim_bridge.cpp` 7케이스(센서 라운드트립 전류×3·엔코더·VDC / 전DAL경유 / DAL경유 i_q추종 / 온도OTP·VDC UVP 보호 coast). 전체 `ctest` **93/93**(91→93, 회귀0). `sim_runner` 모든 DAL 경유 end-to-end 정상(토크·속도 FocDrive판과 동일 = 충실). 설계: `docs/Design/drive-core-faithful-dal.md`.
- **i_q 추종 잔차 메모**: ~15%(0.17/0.2)는 비결합 PI의 dq 교차결합(ω_e·L·i) 외란 — 양자화 아님(센서 라운드트립으로 분리검증). 디커플링 FF는 후속.
- **남은 orphan**: `sim/dummy_plant.hpp` 미사용(sim_runner가 PmsmPlant 사용) — `sim-loop-skeleton.md` 참조라 보류.
- **다음 태스크**: **[`feat-discrete-timing`]**(M4, in_progress) 멀티레이트 스케줄러 — 62.5μs(16kHz) 기본 박동 + ÷2(속도 8kHz)/÷4(위치 4kHz) 데시메이션. `DriveCore_CurrentIsr`를 매 박동 호출하는 스케줄러 골격. 서브스텝 불필요(전기 시정수 10ms ≫ 62.5μs). 그 위에 캐스케이드(속도·위치 PI).

### 세션: 2026-06-17 (feat-drive-core-c 완료 — FOC 풀루프 폐루프 결선)
- **`feat-drive-core-c` 완료**: 드라이브 C 코어(`CurrentController`) ↔ `PmsmPlant`(C++)를 sim 폐루프로 결선. 신규 `sim/foc_drive.{hpp,cpp}` — `FocDrive` 어댑터(InputProvider 형태) + `dutyToPhaseVoltage` 인버터 seam(`v=(duty−0.5)·Vdc`). `sim/sim_loop`의 `InputProvider`에 `prevOutput` 인자 추가(폐루프 표현, 틱 루프 재사용). `sim_runner` DummyPlant→PmsmPlant+FocDrive 교체.
- **핵심 설계 정정(사용자 피드백)**: 출력단은 **반드시 게이트드라이버 `writeDuty` mock seam 경유**(실 신호 체인 + 저장된 출력단 결정 + mock 주석의 SimulationBridge 의도와 일치). 입력단은 `CurrentController_Update`가 이미 순수 함수라 mock 미경유 직접 주입. 듀티→상전압 변환은 mock 캡처(`GetLastDuty`)를 읽는 바인딩 계층에 격리.
- **결정 확정**: (a) θ_e=`electricalAngleRad(θ_m,P)`, (b) 입력단 직접주입+출력단 게이트드라이버 seam, (c) 단일 dt(멀티레이트·서브스텝은 M4 `feat-discrete-timing`).
- **검증(증거)**: RED(foc_drive 부재 configure 실패)→GREEN. `Tests/test_foc_drive.cpp` 5케이스: 인버터 중심값·**i_q 0.2A 추종(오차<0.03)**·무지령 정지유지·**출력단 seam 통과**·게이트 차단 coast. 전체 `ctest` **91/91**(86→91, 회귀 0). `sim_runner` 2000틱 end-to-end 정상(토크·속도·상전류 비영, 고속 전압포화는 물리적 정상).
- **남은 정리(orphan)**: `sim/dummy_plant.hpp`가 미사용 — sim_runner 유일 사용처였음. `docs/Design/sim-loop-skeleton.md`가 참조 중이라 보류(삭제 시 doc 참조 동반 갱신 필요).
- **다음 태스크 (Next Steps)**:
  1. **[`feat-cascade-loops`]** (현재 in_progress, Phase 5) 전류 루프 위에 속도→위치 루프를 카운터 데시메이션(멀티레이트)으로 캐스케이드. 16kHz 전류 기준. `FocDrive`의 targetIq를 속도 루프 출력으로 구동하는 구조.
  2. **[`feat-ds402-fsm`]**, **[`feat-portability-litmus`]** (Phase 5 나머지). **[`feat-discrete-timing`]**(M4) dt 안정성/서브스텝.

### 세션: 2026-06-15 (feat-afpm-model 완료 — Phase 4 dq 모델 3종 종료)
- **`feat-afpm-model` 완료 (새 물리 코드 0)**: `motor_presets.hpp`에 `afpmPreset()`(축방향 자속 — R=0.5, Ld=Lq=0.005, λm=0.15, P=8 등) 추가. `PmsmPlant`·물리 모듈 불변.
- **검증(증거)**: RED(afpmPreset 미정의 컴파일실패)→GREEN(2/2). AfpmPresetSanity·SamePlantCodeRunsAfpm(같은 코드 AFPM 가속). 전체 `ctest` **86/86**(84→86, 회귀 0). **SPMSM/IPMSM/AFPM 다형성=파라미터 확정**.
- **결정 사항**: Phase 4 dq 모델 3종 종료. **BLDC(옵션)는 건너뜀** — 유일하게 사다리꼴 역기전력 등 새 물리 필요, 추후. 다음은 Phase 5 메인 경로. feature_list 전이 `feat-afpm-model`→done, `feat-drive-core-c`→in_progress(deps gatedriver-pwm·spmsm-model 둘 다 done).
- **다음 태스크 (Next Steps)**:
  1. **[`feat-drive-core-c`]** (현재 in_progress, Phase 5) 핵심: **드라이브 코어(순수 C, Control/foc + current_controller) ↔ PmsmPlant(C++) 를 sim 루프에서 결선**해 FOC 풀루프를 닫는다. 한 틱: plant 상전류·θ → (C 코어)CurrentController_Update → SVPWM duty → (게이트드라이버 writeDuty seam, 듀티→상전압 변환) → plant.step. **sim_runner의 DummyPlant를 PmsmPlant로 교체**(앞서 연기한 작업이 여기서 실현). 경계: C 코어는 float/이식성 유지, C↔C++ 결선은 sim 측 어댑터. ※ 결정 필요: (a)θ_e 피드백으로 park 정렬, (b)전류 mock(CurrentInterface)·게이트드라이버 mock에 plant 값을 주입하는 어댑터 형태, (c)전기 substep vs 단일 dt. Design-First 먼저.
  2. **[`feat-cascade-loops`]**, **[`feat-ds402-fsm`]**, **[`feat-portability-litmus`]** (Phase 5 나머지).

### 세션: 2026-06-15 (feat-ipmsm-model 완료 — 다형성=파라미터 입증)
- **`feat-ipmsm-model` 완료 (새 물리 코드 0)**: `plant/motor_presets.hpp`(헤더 전용)에 `spmsmPreset()`(Ld=Lq)·`ipmsmPreset()`(Ld≠Lq, Lq>Ld) 추가. `PmsmPlant`·물리 모듈 **불변** — 파라미터만 교체.
- **검증(증거)**: RED(motor_presets.hpp 부재 컴파일 실패)→GREEN(3/3). PresetsSanity·SamePlantCodeRunsIpmsm(같은 코드 IPMSM 가속)·ReluctanceTorqueActiveForIpmsm(릴럭턴스 항 (3/2)P(Ld-Lq)id·iq 활성·무돌극과 다름). 전체 `ctest` **84/84**(81→84, 회귀 0).
- **결정 사항**: 프리셋 위치 = `plant/motor_presets.hpp`(테스트·sim·드라이브 공유, 인자 없는 named). feature_list 전이 `feat-ipmsm-model`→done, `feat-afpm-model`→in_progress.
- **다음 태스크 (Next Steps)**:
  1. **[`feat-afpm-model`]** (현재 in_progress) IPMSM과 **동일 패턴**: `motor_presets.hpp`에 `afpmPreset()` 추가(축방향 자속 대표 파라미터 — dq 모델 동일, 파라미터만) + `Tests/test_afpm_model.cpp`(프리셋 sanity + 같은 PmsmPlant 구동). 새 물리 없음. ※ AFPM 대표 파라미터 값만 정하면 됨(극쌍수 많고 인덕턴스 낮은 경향 등).
  2. **[`feat-discrete-timing`]**(M4) dt 안정성/멀티레이트. 3. **[`feat-bldc-model`]**(옵션, 사다리꼴 역기전력 — 유일하게 새 물리 필요).

### 세션: 2026-06-15 (feat-spmsm-model 완료 — Phase 4 첫 모델, 조립)
- **`feat-spmsm-model` 완료**: `plant/pmsm_plant.{hpp,cpp}` — `PmsmPlant : IMotorPlant`. M1·M2·M3을 한 틱으로 **배선만**(새 물리식 없음): θ_e=electricalAngleRad(θ_m,P), ω_e=P·ω_m → clarke→park(θ_e)→v_dq → pmsmDqStep→i_dq+T → mechanicalStep→ω,θ → invPark(θ_e)→invClarke→상전류. reset/step/setLoadTorque. **단일 dt·단일 θ_e(시작시점)** 컨벤션(멀티레이트·1-tick 지연은 M4).
- **검증(증거)**: RED(핵심 4실패)→GREEN(6/6). 테스트가 회전자각 피드백 기반 **field-aligned v_q** 구동(테스트 전용 voltage-mode): 가속→정착, v_q<0 역회전, 부하↑→정상속도↓. 전체 `ctest` **81/81**(75→81, 회귀 0).
- **결정 사항**:
  - SPMSM/IPMSM/AFPM은 PmsmPlant 코드 공유, `MotorParams`만 차이(파일 안 만듦).
  - **sim_runner의 DummyPlant 교체 연기**: PmsmPlant를 루프에서 제대로 구동하려면 회전자각 피드백 구동(FOC)이 필요 → Phase 5(feat-drive-core-c). 현재 sim_runner는 DummyPlant 유지(개루프 데모), PmsmPlant는 테스트로 검증.
  - feature_list 전이: `feat-spmsm-model`→done, `feat-ipmsm-model`→in_progress.
- **다음 태스크 (Next Steps)**:
  1. **[`feat-ipmsm-model`]** (현재 in_progress) **새 물리 파일 없음** — `MotorParams` 프리셋(Ld≠Lq)로 같은 PmsmPlant 구동. 릴럭턴스 토크 검증: 동일 i_d≠0·i_q 상태에서 IPMSM(Ld≠Lq) 토크 ≠ SPMSM(Ld=Lq) 토크, 차이가 (3/2)P(Ld-Lq)i_d·i_q 와 일치. 다형 계약(같은 코드, 파라미터만 교체) 입증. Design-First(요구/설계/테스트 docs는 간략 — 파라미터+테스트 중심). ※ 파라미터 프리셋을 어디 둘지(예: `plant/motor_presets.*` 또는 테스트 헬퍼)만 결정.
  2. **[`feat-afpm-model`]** 동일 패턴(파라미터 교체). 3. **[`feat-discrete-timing`]**(M4). 4. **[`feat-bldc-model`]**(옵션).

### 세션: 2026-06-15 (feat-mechanical-dynamics 완료 — Phase 3/M3)
- **파일 정책 확정 (사용자 확인)**: plant/는 **역할별 분리**(transform/pmsm_dq/mechanical/모델조립). feature_list 항목마다 파일을 만들지 않음 — 특히 SPMSM/IPMSM/AFPM은 수식 동일·파라미터만 달라서 파일 없이 `MotorParams` 프리셋으로 처리, `IMotorPlant` 구현체 1개(pmsm_plant)가 공통. 예상 최종: transform/pmsm_dq/mechanical/pmsm_plant(+presets).
- **`feat-mechanical-dynamics` 완료**: `plant/mechanical.{hpp,cpp}`(double, 순수 함수).
  - `mechanicalStep(input, params)`: `J·dω/dt=T-B·ω-τ_load`, `dθ/dt=ω` semi-implicit Euler(ω 먼저 갱신 후 θ에 새 ω). `MechanicalState`(θ_m,ω_m)/`MechanicalInput`(prevState/torqueNm/loadTorqueNm/dtSec). J=inertiaKgM2, B=frictionNms.
  - `electricalAngleRad(θ_m, P)`: θ_e=P·θ_m 를 [0,2π) fmod 래핑(장시간 sin/cos 정밀도 보호).
  - 방어: J<=0/dt<=0 → prev 반환.
- **검증(증거)**: RED(스텁 6실패)→GREEN(6/6). 기계 1차응답 τ=J/B·정상상태 (T-τ_load)/B, 각도 적분(θ=ω·t), 전기각 래핑 확인. 전체 `ctest` **75/75**(69→75, 회귀 0).
- **결정 사항**: feature_list 전이 `feat-mechanical-dynamics`→done, `feat-spmsm-model`→in_progress(Phase 4 — 변환+전기+기계 조립이 다음 자연 단계, DummyPlant 대체). ※ M4 discrete-timing보다 SPMSM 조립을 우선(루프 폐쇄·다형성 검증).
- **다음 태스크 (Next Steps)**:
  1. **[`feat-spmsm-model`]** (현재 in_progress, Phase 4) `plant/pmsm_plant.{hpp,cpp}` — `IMotorPlant` 구현. 한 틱: 상전압 Uvw →clarke→park(θ_e)→ v_dq →pmsmDqStep→ i_dq+T →mechanicalStep→ ω_m,θ_m → θ_e=electricalAngleRad → i_dq →invPark→invClarke→ 상전류 Uvw 출력. reset(params)/step(input,dt)/setLoadTorque. SPMSM=Ld=Lq 파라미터 프리셋. 멀티레이트(전기 dt < 기계 dt) 여부는 일단 단일 dt로 시작(세부 타이밍은 feat-discrete-timing/M4). sim_runner의 DummyPlant를 pmsm_plant로 교체. ※ 전기 적분 substep 개수/θ_e 갱신 시점(1-tick 지연) 결정 필요.
  2. **[`feat-discrete-timing`]** (M4) dt 안정성/멀티레이트.

### 세션: 2026-06-15 (feat-pmsm-dq-core 완료 — Phase 2/M2)
- **분해 결정**: dq 전기 동역학을 독립 모듈로 분리. PMSM dq 방정식은 SPMSM/IPMSM 공통이고 파라미터(Ld=Lq vs Ld≠Lq)만 다르므로 전기 코어 하나가 모든 모델 처리. 기계 동역학(M3)·IMotorPlant 결선(SPMSM, Phase4)은 별개.
- **`feat-pmsm-dq-core` 완료**: `plant/pmsm_dq.{hpp,cpp}`(namespace plant, double, 순수 함수).
  - `pmsmDqStep(input, params)`: dq 전압식 Forward Euler 적분. `di_d/dt=(v_d-R·i_d+ω_e·Lq·i_q)/Ld`, `di_q/dt=(v_q-R·i_q-ω_e·Ld·i_d-ω_e·λm)/Lq`. 인자 4개 초과라 `PmsmDqInput`(prevState/voltageDqVolt/omegaElecRadSec/dtSec)로 묶음.
  - `pmsmTorqueNm`: T=1.5·P·(λm·iq+(Ld-Lq)·id·iq).
  - 타입 재사용: `Dq`(plant_transform), `MotorParams`(imotorplant). 방어: Ld/Lq/dt<=0 → 적분 없이 prev 반환.
- **검증(증거)**: RED(스텁 5실패)→GREEN(5/5). 회전자 클램프(ω_e=0) step → 전기 시정수 τ=Ld/R 1차 응답·정상상태 v_d/R 확인. 단스텝 해석값(back-EMF λm·ω_e 포함)·speed coupling 부호·토크식(돌극/비돌극) 일치. 전체 `ctest` **69/69**(64→69, 회귀 0).
- **결정 사항**: feature_list 전이 `feat-pmsm-dq-core`→done, `feat-mechanical-dynamics`→in_progress(M3 — M번호상 M4 discrete-timing보다 선행, 루프 폐쇄가 더 시급). ※ 이 순서는 사용자 재조정 가능.
- **다음 태스크 (Next Steps)**:
  1. **[`feat-mechanical-dynamics`]** (현재 in_progress, M3) `J·dω/dt=T-B·ω-τ_load`, `dθ/dt=ω`, `θ_e=P·θ_m`. pmsm_dq의 토크를 받아 ω·θ 적분. i_q 주입→가속→정상상태 속도(ω_ss=(1.5Pλm·iq)/B). Design-First. ※ 전기(pmsm_dq)+기계+변환을 어디서 합쳐 한 틱을 구성할지 — feat-spmsm-model(IMotorPlant 구현체)에서 통합할지, 기계 코어도 pmsm_dq처럼 독립 함수로 둘지 결정 필요(후자 권장: `mechanicalStep` 순수 함수).
  2. **[`feat-discrete-timing`]** (M4) dt 안정성/멀티레이트.

### 세션: 2026-06-15 (feat-plant-transform 완료 — Phase 1/M1)
- **설계 논의 (사용자 주도)**: Clarke/Park 방향 — 정변환은 전류(모터→드라이브), 역변환은 전압(드라이브→모터). plant는 거울상이라 정변환을 전압에·역변환을 전류에 적용(반전). **InvClark 오판 정정**: 처음 "코어에서 InvClark 미사용(죽은 코드)"라 했으나, 사용자가 `FOC_SVPWM` 내부 호출(`foc.c:110`, min-max 공통모드 주입 방식)을 지적 → 철회. InvClark은 코어(SVPWM 내부)·plant(전류 출력) 모두 필요. (교훈: 사용처 grep 시 같은 파일 내부도 포함할 것.)
- **InvClark 위치 리팩터 논의**: 사용자가 "InvClark을 SVPWM 밖(current_controller)에서 명시 호출이 깔끔하지 않냐" 제안 → 추상화 경계 트레이드오프 논의 후, αβ가 SVPWM의 자연스러운/이름 일치 경계이고 abc 변환은 min-max 알고리즘 디테일이라 **현행 유지(내부 호출)** 합의. 코어 리팩터는 별도 작업. plant에선 어차피 InvClarke가 명시적으로 드러남.
- **`feat-plant-transform` 완료 (A안)**: `plant/plant_transform.{hpp,cpp}`(namespace plant, double) — `clarke`/`park`/`invPark`/`invClarke`. 코어 float `FOC_*`를 **호출하지 않고** double로 재구현(정밀도 정책), amplitude-invariant 컨벤션은 코어와 통일. `Uvw`/`AlphaBeta`/`Dq` 값 타입. clarke는 균형 가정 없는 3입력 amplitude-invariant 형(코어 2입력 단축형과 균형 입력서 동일).
- **검증(증거)**: RED(스텁 5실패)→GREEN(5/5). 핵심: **ConventionMatchesDriveCore** 테스트가 plant(double)≈코어 `FOC_*`(float) float오차내 일치를 직접 입증(drive_core 링크해 비교). round-trip 3종 + 균형 정현파→dq 상수(d=피크진폭, q=0). 전체 `ctest` **64/64**(59→64, 회귀 0).
- **결정 사항**:
  - A안(plant용 double 재구현) 확정 — B(코어 float 호출)는 다운캐스트로 정밀도 정책 위반.
  - 코어 `Control/foc` 무변경(컨벤션 일치 테스트에서 참조만). InvClark 리팩터 보류(별도 작업).
  - feature_list 전이: `feat-plant-transform` → done, `feat-pmsm-dq-core` → in_progress.
- **다음 태스크 (Next Steps)**:
  1. **[`feat-pmsm-dq-core`]** (현재 in_progress, Phase 2/M2) dq 전류 적분(Forward Euler): `v_d = R·i_d + Ld·di_d/dt - ω_e·Lq·i_q`, `v_q = R·i_q + Lq·di_q/dt + ω_e·(Ld·i_d + λm)`, 토크 `T=(3/2)P[λm·i_q+(Ld-Lq)i_d·i_q]`. plant_transform 사용(상전압→dq, dq전류→상전류). 회전자 클램프 step 전압 → 전기 시정수 L/R 1차 응답 검증. Design-First 먼저. ※ DummyPlant를 실제 모델로 대체하는 시작점(단, 구체 모델 등록은 feat-spmsm-model에서 — dq 코어를 어디에 둘지/SPMSM과 어떻게 나눌지 결정 필요).

### 세션: 2026-06-15 (feat-sim-loop-skeleton 완료 — Phase 0 종료)
- **설계 논의 (사용자 주도)**: 초기 시각화를 왜 지금 하냐(나중에 RViz로?)는 질문에서, RViz=3D 공간 / matplotlib·PlotJuggler=시간축 파형으로 역할이 다름을 정리. 합의: **검증은 단위 테스트, matplotlib는 디버깅 보조(손전등)**. 캡처(틱 루프, 메모리)와 내보내기(writeCsv, 파일)를 분리한 이유 = 파일 I/O 없이 루프 단위 테스트. 플롯 스크립트는 사용자 요청으로 `scripts/`에 포함.
- **`feat-sim-loop-skeleton` 완료**: `sim/` 신규 디렉터리(시뮬 전용 C++, ROS·drive_core 무의존, motor_plant 인터페이스만 의존).
  - `sim/sim_loop.hpp/.cpp`: 고정 dt 틱 루프 `runSimLoop`(reset→매 틱 input주입→step→스냅샷 캡처) + `writeCsv`(헤더+샘플당 1줄, 10컬럼). `SimSample`/`InputProvider`/`SimConfig`.
  - `sim/dummy_plant.hpp`: placeholder `IMotorPlant`(1차 기계 동역학 J·dω/dt=T-B·ω-τ, T∝vU 개루프 가정, 상전류 0). **feat-spmsm-model 에서 실제 PMSM dq 모델로 교체**.
  - `sim/sim_runner.cpp`: 더미 플랜트로 2000틱 돌려 CSV 출력하는 실행 entry.
  - `scripts/plot_sim.py`: CSV→θ·ω·T 파형(matplotlib). matplotlib 미설치/파일 없음 방어.
- **검증(증거)**: TDD RED(스텁→4실패)→GREEN(5/5). sim_runner 스모크: 2000틱→CSV 2001행, ω 0→19.03 rad/s(시정수 J/B=2s, 정상상태 T/B=200 향한 1차응답 — 물리 타당). plot_sim.py py_compile + load_csv 파싱(10컬럼) 확인. 전체 `ctest` **59/59**(54→59, 회귀 0).
- **결정 사항**:
  - 개루프 스켈레톤 + 더미 플랜트로 파이프라인 먼저(시각화·로깅 인프라 조기 확보). 실제 FOC 드라이브 결선은 Phase 5(feat-drive-core-c).
  - CMake: `sim_runner`(항상 빌드) + `sim_loop_test` 추가(글롭 미사용, 명시 등록).
  - feature_list 전이: `feat-sim-loop-skeleton` → done, `feat-plant-transform` → in_progress. **Phase 0 종료**.
- **다음 태스크 (Next Steps)**:
  1. **[`feat-plant-transform`]** (현재 in_progress, Phase 1/M1) plant 내부 abc→αβ(Clarke)→dq(Park) 및 역변환. amplitude-invariant/power-invariant 컨벤션 하나로 통일(docs/Design/units.md 참조). round-trip + 균형 3상→dq 상수(DC) 검증. Design-First 먼저. ※ Control/foc/foc.c 에 이미 Clarke/Park 구현 존재 — plant(C++ double)용 변환을 재구현할지/공유할지 결정 필요(코어=float, plant=double 정밀도 정책).
  2. **[`feat-pmsm-dq-core`]** PMSM dq 동역학 코어(M2) → DummyPlant 대체 시작.

### 세션: 2026-06-15 (DrivePort 폐기 + feat-gatedriver-pwm 완료)
- **설계 재논의 (사용자 주도)**: `DrivePort` C 격리 계층이 기존 DAL 함수포인터 패턴과 **중복**임을 사용자가 지적 → 합의로 **DrivePort 폐기**. 각 DAL이 이미 하드웨어를 함수포인터로 격리하므로 그 위 또 다른 격리 계층은 YAGNI 위반. 별도 `PwmInterface_t` 모듈도 불필요 — 사용자 기존 작동 코드(`GateDriverMock`에 enable+setPwm 공존, `setPwm→SimulationBridge.updateSim`)가 "게이트드라이버=출력단 단일 추상화"를 이미 검증.
- **`feat-gatedriver-pwm` 완료**: 기존 `GateDriverInterface_t`에 `writeDuty` 함수포인터 + `GateDriver_SetDuty` API + `PwmDuty_t`(DAL 자체 타입, Control 비의존) 추가. 입력단(current/encoder/vdc) DAL seam과 **대칭**으로 출력단을 게이트드라이버에 둠. PWM 펄스/데드타임 생성은 여전히 타이머 위임(생성 로직이 아니라 듀티 값 전달 seam만 추가). Fault 래치 시 0 듀티 강제(하드 안전). mock `writeDuty`가 듀티 캡처(시뮬에선 SimulationBridge로 전달 예정).
- **검증(증거)**: RED 선행(컴파일 실패) 확인 → GREEN. `gatedriver_test` 8/8 통과(신규 SetDutyForwardsWhenNotFault/SetDutyForcesZeroOnFault/SetDutyNullHandling 3케이스). 전체 `ctest` 54/54 통과(51→54, 회귀 0).
- **산출물**: `gatedriver.h/.c`, `mock_gatedriver.h/.c`, `Tests/test_gatedriver.cpp` + docs `Requirements/Design/gatedriver.md`(Decision Log 4.4 추가) + `feature_list.json`(feat-driveport-iface → feat-gatedriver-pwm/done 재정의, feat-drive-core-c 의존 갱신).
- **결정 사항**:
  - 추상화 경계는 물리 부품(타이머≠게이트드라이버 칩)이 아니라 **역할(출력단)** 단위. 함수포인터가 내부적으로 서로 다른 페리페럴(writeDuty→타이머 CCR, writeGateEnable→GPIO)에 바인딩되면 충분.
  - 듀티→상전압(× Vdc) 등 **시뮬 전용 변환은 바인딩(mock/bridge) 계층에만 격리**. 코어는 듀티(0~1)만 출력.
  - feature_list 전이: `feat-gatedriver-pwm` → done, `feat-sim-loop-skeleton` → in_progress.
- **다음 태스크 (Next Steps)**:
  1. **[`feat-sim-loop-skeleton`]** (현재 in_progress) 고정 dt 틱 시뮬 루프 골격 + CSV 로깅 + 플롯. IMotorPlant 구현체(SPMSM)가 아직 없으므로, 루프 골격은 더미/단순 plant로 시작하거나 feat-plant-transform/spmsm와 순서 조율 필요. Design-First 먼저.
  2. **[`feat-plant-transform`]** plant 내부 UVW↔dq 변환(M1).

### 세션: 2026-06-14 (feat-imotorplant-iface 완료)
- **수행 내용**:
  - **`feat-imotorplant-iface` 완료**: `plant/imotorplant.hpp`에 `IMotorPlant` 추상 인터페이스(`reset`/`step`/`setLoadTorque` 순수가상 + 가상 소멸자) + 값 타입 `MotorParams`/`PlantInput`/`PlantOutput`. `namespace plant`, `double` 정밀도, camelCase+단위접미사 명명, 기본 멤버 초기화.
  - **CMake**: `motor_plant`를 INTERFACE 라이브러리(헤더 경로 제공)로. `imotorplant_test` 추가. 구체 모델용 `motor_plant_models`(STATIC)는 소스 생기면 활성화되도록 가드.
  - **Design-First 산출물**: `docs/Requirements/imotorplant.md` + `docs/Design/imotorplant.md`.
  - **검증(증거)**: `imotorplant_test` 4케이스(DefaultsAreZeroed/PolymorphicUsage/ResetClearsState/SetLoadTorqueOpposesMotion) 통과. 전체 `ctest` 51/51(47→51, 회귀 0).
- **결정 사항**:
  - 명명: plan의 수학표기(v_u, theta_m) 대신 프로젝트 컨벤션(camelCase+단위접미사)을 채택 — units.md/coding_convention.md/구 model과 일관.
  - 전기각은 PlantOutput에 미포함 — 드라이브가 θ_e = polePairs·mechAngleRad 로 유도(경계 최소화).
  - feature_list 전이: `feat-imotorplant-iface` → done, `feat-driveport-iface` → in_progress.
- **다음 태스크 (Next Steps)**:
  1. **[`feat-driveport-iface`]** (현재 in_progress) `DrivePort` C 함수포인터 격리 경계: `read_phase_currents`/`read_encoder`/`write_pwm_duty`/`get_vdc`. 시뮬=ROS 토픽, MCU=레지스터 바인딩. 드라이브 코어(C)에 위치 → drive_core 라이브러리에 편입. Design-First 먼저.
  2. **[`feat-sim-loop-skeleton`]** 고정 dt 틱 루프 + CSV 로깅 + 플롯(Phase 0 마지막).

### 세션: 2026-06-14 (feat-build-separation 완료 + init.sh ROS2 자동설치)
- **수행 내용**:
  - **`feat-build-separation` 완료**: `Control + DAL + utils`를 단일 `drive_core` STATIC C 라이브러리로 묶음(FAST_CRC 전역). 7개 테스트를 소스 재나열 대신 `drive_core` 링크로 전환. `motor_plant`(C++)/`ros_node`(C++) 타깃은 소스/ROS2 존재 시에만 활성화되는 가드 스캐폴딩으로 추가(글롭 미사용).
  - **Design-First 산출물**: `docs/Requirements/build-separation.md`, `docs/Design/build-separation.md`, `docs/Design/units.md`(SI/rad/초 + float코어/double플랜트 + amplitude-invariant 컨벤션 — foc.c 구현으로 검증).
  - **init.sh ROS2 자동설치 시퀀스 추가**: ros2 부재 시 `ros-jazzy-desktop` 설치(noble→jazzy 매핑, ros2-apt-source 공식 방식) 후 `ros2 pkg list` 검증. 설치/검증 실패 시 전체 중단(hard gate). ※ 실제 설치는 미실행(사용자 보류).
  - **검증(증거)**: `cmake --build build --target drive_core` 단독 성공(libdrive_core.a, ROS 비의존 증명). 전체 빌드 + `ctest` 47/47 통과(회귀 0). plant/ros_node 가드 메시지 정상.
- **결정 사항**:
  - Control/DAL을 별도 라이브러리로 쪼개지 않음 — 이식 경계는 "C 코어↔C++/ROS"이지 "Control↔DAL"이 아니므로 단일 drive_core가 정답(YAGNI).
  - feature_list 상태 전이: `feat-build-separation` → done, `feat-imotorplant-iface` → in_progress(단일 불변 유지).
- **다음 태스크 (Next Steps)**:
  1. **[`feat-imotorplant-iface`]** (현재 in_progress) `plant/` 아래 C++ `IMotorPlant` 인터페이스 + `MotorParams` + `PlantInput`/`PlantOutput` 정의. Design-First(요구사항→설계) 먼저. 소스 추가 후 CMake `PLANT_SOURCES`에 등록하면 `motor_plant` 타깃 자동 활성화.
  2. **[`feat-driveport-iface`]** `DrivePort` C 함수포인터 격리 경계.

### 세션: 2026-06-14 (Python 시뮬 제거 + 하네스 재구축 + ROS 설계 확정)
- **수행 내용**:
  - **Python UI 시뮬레이션 + 플랜트 모델 전면 제거**: `UI/`(PyQt6+ctypes 대시보드), `.venv/`, `model/`(pmsm.c/pmsm_simulator.c 물리모델), `Tests/test_pmsm.cpp` 삭제. `CMakeLists.txt`에서 `pmsm_sim_shared`(.so)·`pmsm_test`·model include 블록 제거. **드라이브 코어(Control/·DAL/·mocks/·utils/)는 완전 불변** — git diff로 무변경 확인.
  - **검증**: `cmake -S . -B build && cmake --build build && ctest` → 7개 타깃 빌드, 47/47 통과. 삭제로 인한 회귀 없음 확인.
  - **문서 정합화**: `CLAUDE.md`에서 Python UI 섹션·ctypes 동기화 경고·아키텍처 다이어그램의 UI/model 레이어·멀티레이트 시뮬레이터 패턴 제거 → ROS2 재작성 예정 섹션으로 대체. `ReadMe.md`는 참조 없어 불변.
  - **ROS2 트랙 설계 확정 & 하네스 재구축**: `motor_plant_sim_plan.md`의 Phase 0~6을 평면 feature 배열(22개 트랙 항목 + 7개 done)로 분해해 `feature_list.json` 작성(상태 머신 + in_progress 단일 불변). `init.sh` 4단계 파이프라인(의존성→빌드→검증게이트→시작) 작성. 이 `claude-progress.md` 시드.
- **결정 사항**:
  - 구 C 플랜트(`model/`)는 **재사용하지 않고 폐기** — ROS에서 C++ `IMotorPlant` 인터페이스로 처음부터 재작성.
  - 언어 분리 정책: drive 코어=순수 C(MCU 이식), plant=C++(다형성), ROS2 노드=C++(rclcpp).
  - feature_list.json은 **평면 구조 + 의존성 그래프** (계층 트리 아님).
  - 파일 위치: `init.sh`·`feature_list.json`·`claude-progress.md` 모두 프로젝트 루트.
- **미해결/주의**:
  - 구 하네스 규칙북 `.agents/harness/AGENTS.md`는 git에서 삭제된 상태(미복원). 하네스를 완전히 운용하려면 복원 권장.
  - `ROS2`(Jazzy)는 현재 미설치 — `init.sh`가 ROS2 부재 시 `ros-jazzy-desktop`을 자동 설치 후 검증한다(Ubuntu 24.04 Noble→Jazzy 매핑). 설치/검증 실패 시 전체 파이프라인 중단(hard gate). 따라서 첫 `./init.sh` 실행은 수백 MB~GB 다운로드를 동반함.
- **다음 태스크 (Next Steps)**:
  1. **[`feat-build-separation`]** CMake를 drive(C)/plant(C++)/ros-node(C++) 별도 타깃으로 분리. C 코어가 ROS 없이 독립 빌드되는 경계를 빌드 레벨에서 강제. SI/rad/초 단위 정책 문서화.
  2. **[`feat-imotorplant-iface`]** `IMotorPlant` C++ 인터페이스 + `MotorParams` + `PlantInput`/`PlantOutput` 구조체 정의(Design-First: `docs/Requirements/` → `docs/Design/` 먼저).
  3. **[`feat-driveport-iface`]** `DrivePort` C 함수포인터 격리 경계 정의.
  - 각 피처는 Design-First TDD(요구사항→설계→RED 테스트→GREEN 구현) 순서. 완료 시 `feature_list.json` status 갱신 + 이 로그에 세션 기록 추가.

---

## 3. 작업 규약 (요약)

- **단일 작업 원칙**: `feature_list.json`의 `in_progress`는 항상 하나. 의존성이 모두 `done`이어야 다음 피처 착수.
- **검증 게이트**: 완료 주장 전 `./init.sh` 통과(빌드 + ctest 100%)가 증거. "통과할 것이다"는 금지, 실행 결과만 인정.
- **세션 종료 시**: ① 이 파일에 세션 이력/다음 태스크 갱신 ② `feature_list.json` status·evidence 갱신 ③ 리포지토리가 빌드 가능한 상태인지 확인.
