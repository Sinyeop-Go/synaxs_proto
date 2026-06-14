# claude-progress.md — sinaxis-proto 진척 로그

> **이 파일의 역할**: 세션 간 연속성을 위한 핸드오프 로그. **매 세션이 끝날 때 갱신**하고, **새 세션은 작업 전 먼저 읽는다.** 컨텍스트 리셋 시 유실을 막는다.
>
> **새 세션 시작 절차**: ① 이 파일을 읽는다 → ② `./init.sh`로 빌드/테스트 통과 확인 → ③ `feature_list.json`에서 `in_progress`(항상 하나) 피처와 의존성을 확인 → ④ 작업 시작.

---

## 1. 진행률 요약

- **전체 진행률**: 기반 드라이브 코어 완료(7개 모듈), ROS2 모터 plant 시뮬레이션 트랙 착수 직전.
- **빌드 상태**: ✅ 빌드 가능 / `drive_core`(C) + `motor_plant`(C++ INTERFACE) + 8개 테스트 타깃 전원 통과 (`ctest` 51 케이스).
- **현재 단계**: Phase 0 진행 중 — `feat-build-separation`·`feat-imotorplant-iface` 완료(done), `feat-driveport-iface`(DrivePort C 격리 경계)가 `in_progress`.

### 완료된 기반 (drive core, status=done)
- [x] NVM DAL — CRC-16/32 무결성 (`feat-nvm-dal`)
- [x] VDC DAL — OVP/UVP 진단 (`feat-vdc-dal`)
- [x] TEMP DAL — NTC 비선형 + OTP/UTP (`feat-temp-dal`)
- [x] Encoder DAL — 싱글턴/멀티턴/결합형 (`feat-encoder-dal`)
- [x] Gate Driver DAL — PWM 듀티 출력 (`feat-gatedriver-dal`)
- [x] Current DAL — 3상 전류 취득 (`feat-current-dal`)
- [x] FOC Current Controller — Clarke→Park→dq PI→SVPWM (`feat-current-controller`)

### ROS2 시뮬레이션 트랙 (status=todo, 상세는 feature_list.json)
- [~] **Phase 0** 스캐폴딩: [x] 빌드 3분할 / [x] IMotorPlant / [ ] DrivePort / [ ] 시뮬 루프 골격
- [ ] **Phase 1** 변환 계층: plant 내부 UVW↔dq + round-trip
- [ ] **Phase 2** 전기 동역학: PMSM dq 코어 + 이산/멀티레이트 타이밍
- [ ] **Phase 3** 기계 동역학 + 전기-기계 커플링
- [ ] **Phase 4** 모델 다형성: SPMSM → IPMSM → AFPM (옵션 BLDC)
- [ ] **Phase 5** 드라이브 결합: 순수 C 코어 + 캐스케이드 + DS402 + 이식성 리트머스
- [ ] **Phase 6** ROS2 노드: lock-step /clock + drive_node/plant_node + 토픽 + RViz + rosbag/PlotJuggler

> 전체 설계·이론 커리큘럼: `docs/motor_plant_sim_plan.md` 참조.

---

## 2. 세션 작업 이력 (Handoff Logs)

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
