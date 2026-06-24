# Sinaxis-Proto (PMSM 서보 제어 펌웨어 + ROS2 시뮬레이션 프로토타입)

하드웨어 독립(HAL/DAL) 아키텍처의 **PMSM 서보 제어 펌웨어** 프로토타입입니다. 실제 MCU 없이 PC에서 **FOC 전류제어 + 캐스케이드(속도/위치) + DS402 상태머신 + 모터 물리 모델**을 시뮬레이션하고, Google Test로 단위 검증합니다.

드라이브 코어는 **순수 C로 작성**되어 나중에 그대로 실제 MCU 펌웨어로 이식하는 것을 전제로 합니다. 시뮬레이션에서는 DAL 함수 포인터에 메모리 기반 **Mock**을, 실제 타깃에서는 벤더 **HAL**을 바인딩하며 **코어 코드는 불변**입니다.

---

## 1. 주요 특징 (Key Features)

- **하드웨어 독립 설계** — 함수 포인터 인터페이스로 상위 제어 로직과 하위 드라이버(ADC·Flash·PWM·I/O)를 완전 격리. 시뮬=Mock, MCU=HAL 교체만으로 동일 코어 구동.
- **시뮬↔MCU 동형 구조** — `DriveApp`(① 드라이버 등록·초기화 → ② 백그라운드 슈퍼루프 → ③ ADC-EOC ISR)가 시뮬과 실제 MCU에서 동일. 드라이버 바인딩만 플랫폼별로 다름.
- **FOC 전류제어** — Clarke·Park·역변환·SVPWM + dq PI. amplitude-invariant 컨벤션 통일.
- **멀티레이트 캐스케이드** — 위치(4kHz) → 속도(8kHz) → 토크/전류(16kHz). 62.5μs 기본 박동 + 데시메이션. 센서는 박동당 1회 읽어 스냅샷 공유.
- **런타임 모드 전환(무충격)** — 토크/속도/위치 모드를 운전 중 전환. 적분기 리셋 + 측정값 씨딩으로 출력 점프 방지(bumpless).
- **DS402(CiA 402) 상태머신** — 표준 8-상태 전원/구동 시퀀스 + Controlword/Statusword + Quick Stop + Fault + Modes of Operation. Operation Enabled에서만 게이트 ON.
- **ROS2 시뮬레이션 + 시각화** — RViz(모터 3D 회전) + PlotJuggler(UVW 전류·위치·속도·토크 그래프).
- **TDD** — 모든 기능 RED→GREEN→REFACTOR. Google Test, FetchContent 자동 획득.

---

## 2. 아키텍처 및 디렉터리 구조

데이터는 위→아래로 한 방향 의존(상위는 하위를 알지만 그 반대는 없음).

```
sinaxis-proto/
├── Control/               # FOC 전류제어 (← MCU 이식 대상 C 코어)
│   ├── current/           #   current_controller (dq PI → SVPWM)
│   ├── foc/               #   Clarke·Park·역변환·SVPWM
│   └── pid/               #   PI 제어기
├── DAL/                   # Device Abstraction Layer (함수 포인터 주입)
│   ├── nvm vdc temp encoder gatedriver current  + drivers.h
├── APP/                   # 드라이브 펌웨어 애플리케이션 (순수 C, 시뮬/MCU 공유)
│   ├── drive_core         #   모든 DAL 경유 FOC ISR 본체 + 캐스케이드 + 모드 전환
│   ├── drive_scheduler    #   멀티레이트 박동(62.5μs + ÷2/÷4 데시메이션)
│   ├── drive_app          #   ① 초기화 ② 백그라운드 ③ ADC-EOC ISR 진입 구조
│   └── drive_ds402        #   CiA 402 전원/구동 상태머신
├── plant/                 # 모터 물리 모델 (C++, 시뮬 전용, double 허용)
│   ├── pmsm_dq mechanical pmsm_plant  + motor_presets (SPMSM/IPMSM/AFPM)
├── sim/                   # 시뮬 결선
│   ├── sim_bridge         #   plant ↔ 모든 DAL mock ↔ 드라이브 코어 (ADC/인버터 대역)
│   └── sim_loop sim_runner
├── ros/                   # ROS2 시뮬 + 시각화 (단독 CMake, colcon 불필요)
│   ├── src/sinaxis_node   #   MCU 펌웨어와 동형 구조의 시뮬 노드
│   ├── urdf/ rviz/ launch/ plotjuggler/
├── mocks/                 # 단위 테스트용 메모리 기반 Mock 드라이버
├── Tests/                 # Google Test 유닛/통합 테스트
├── docs/                  # Requirements / Design / Tests 3종 세트
├── platform/              # 실제 MCU 타깃 HAL 바인딩 (골격, 추후)
├── utils/                 # CRC 등
├── init.sh                # 자가 검증 파이프라인 (deps→build→ctest→start)
└── CMakeLists.txt
```

### 핵심 설계 패턴: DAL 함수 포인터 주입
각 DAL 모듈은 설정·상태 필드와 함께 `init`/`readRaw`/`convert`/`writeDuty` 같은 함수 포인터를 구조체에 담습니다. 상위 로직은 이 포인터만 호출하므로 하드웨어를 모릅니다. 테스트는 `mocks/`의 메모리 구현을, 실제 타깃은 레지스터 드라이버를 바인딩하며 **코어는 불변**입니다.

### 데이터 흐름 (FOC 한 사이클)
```
상전류(U·V·W)·로터각 θ·Vdc → CurrentController_Update
  (Clarke→Park→dq PI→역Park→SVPWM) → 게이트드라이버 듀티 출력 → 인버터/플랜트
```

---

## 3. 모듈 요약

| 계층 | 모듈 | 역할 |
|---|---|---|
| Control | foc / pid / current_controller | Clarke·Park·SVPWM, PI, dq 전류제어 |
| DAL | nvm | Flash/EEPROM + CRC-16/32 무결성 |
| DAL | vdc / temp | DC링크 전압(OVP/UVP) / 온도(OTP/UTP, NTC 비선형) |
| DAL | encoder | 싱글턴/멀티턴 각·속도 복원 |
| DAL | current / gatedriver | 3상 전류 취득 / PWM 듀티 출력·Fault·Enable |
| APP | drive_core / drive_scheduler | FOC ISR + 캐스케이드 + 모드전환 / 멀티레이트 박동 |
| APP | drive_app / drive_ds402 | 시뮬·MCU 공유 진입 구조 / CiA 402 상태머신 |
| plant | pmsm_dq / mechanical / pmsm_plant | 전기·기계 동역학(SPMSM/IPMSM/AFPM 파라미터 다형성) |

---

## 4. 빌드 및 테스트

### 4.1 빠른 시작 (자가 검증 파이프라인)
```bash
./init.sh            # 의존성 확인/설치 → 빌드 → 전체 ctest → 시작
./init.sh --no-start # 검증까지만
```

### 4.2 수동 빌드
```bash
cmake -S . -B build
cmake --build build
ctest --test-dir build -V          # 전체 테스트
./build/current_controller_test    # 단일 모듈 실행
```
> 새 모듈 추가 시 `CMakeLists.txt`에 `add_executable` + `gtest_discover_tests` 블록을 직접 추가합니다(자동 글롭 없음). GoogleTest는 FetchContent로 자동 다운로드됩니다.

---

## 5. ROS2 시뮬레이션 / 시각화

ROS2(Jazzy) 환경에서 모터 회전(RViz)과 신호 그래프(PlotJuggler)를 함께 볼 수 있습니다. `ros/`는 colcon 없이 단독 CMake로 빌드합니다(`init.sh`가 ROS2·PlotJuggler 자동 설치).

```bash
cd ros && source /opt/ros/jazzy/setup.bash && cmake --build build
cd ..

# RViz(3D) + PlotJuggler(그래프) 동시 실행
ros2 launch ros/launch/demo.launch.py mode:=velocity target:=5.0
ros2 launch ros/launch/demo.launch.py mode:=position target:=3.0
ros2 launch ros/launch/demo.launch.py mode:=current  target:=1.0
#   rviz:=false / plotjuggler:=false 로 개별 비활성
```

- **시뮬 노드(`sinaxis_node`)**는 실제 MCU 펌웨어 흐름을 그대로 따릅니다: ① 드라이버 등록·초기화 → ② 백그라운드 슈퍼루프(20ms ROS 타이머) → ③ 가상 ADC-EOC ISR 320회/프레임(lock-step 가상시간).
- DS402 시동 시퀀스(Controlword 0x06→0x07→0x0F)를 거쳐 Operation Enabled에 도달해야 게이트가 열려 모터가 구동됩니다.
- PlotJuggler는 `/sinaxis/current_u|v|w`, `/sinaxis/position|velocity|torque` 토픽을 미리 배치된 레이아웃으로 표시합니다.

---

## 6. 코딩 컨벤션 (요약)

- **명명**: 변수·함수 `camelCase`, 타입 `PascalCase`+`_t`, 매크로·상수 `UPPER_SNAKE_CASE`, 포인터 `p` 접두사.
- **서보 단위 명시**: 역할 접두사(`target`/`actual`/`cmd`/`err`/`limit`) + 단위 접미사(`Rad`/`RadSec`/`Rpm`/`Amp`/`Pulse` 등). 예: `targetIqAmp`, `actualVelocityRadSec`.
- **방어 코드 우선**: 모든 제어/공개 함수 도입부에서 파라미터·함수 포인터 `NULL` 검사 최우선.
- **이식성(C 코어)**: 동적 할당 금지, 정적 상태, `float` 통일, OS/ROS/printf 의존성 유입 금지. 시뮬 전용 플랜트(C++)만 `double` 허용.
- **파일 포맷**: `.h`/`.c` Doxygen 헤더 + 섹션 배너 주석, 헤더 `extern "C"` 가드.

문서(README/docs/rules)는 한국어로 작성합니다.
