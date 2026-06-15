# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

## 프로젝트 개요

하드웨어 독립(HAL/DAL) 아키텍처의 PMSM 서보 제어 펌웨어 프로토타입. 실제 MCU 없이 PC에서 FOC 전류제어와 모터 물리 모델을 시뮬레이션하고, Google Test로 단위 검증한다. 드라이브 코어는 나중에 실제 MCU 펌웨어로 이식하는 것을 전제로 한다.

문서는 한국어로 작성한다(README/docs/rules 전체가 한국어).
설명을 할 때는 고등학생이 이해하기 쉽도록 설명한다.

## 빌드 & 테스트

```bash
# 빌드 (build/ 는 .gitignore 대상, 매번 재생성 가능)
cmake -S . -B build
cmake --build build

# 전체 테스트
ctest --test-dir build -V

# 단일 모듈 테스트 (실행 파일 직접 실행이 가장 빠름)
./build/encoder_test
./build/current_controller_test

# 특정 테스트 케이스만
./build/current_controller_test --gtest_filter='SuiteName.CaseName'
```

테스트 타깃: `nvm_test`, `vdc_test`, `temp_test`, `encoder_test`, `gatedriver_test`, `current_test`, `current_controller_test`. **새 모듈을 추가하면 `CMakeLists.txt`에 `add_executable` + `gtest_discover_tests` 블록을 직접 추가해야 한다** (자동 글롭 없음).

GoogleTest는 `FetchContent`로 빌드 시 자동 다운로드된다. NVM 테스트는 `FAST_CRC` 컴파일 정의로 테이블 기반 CRC를 사용한다.

## 아키텍처

데이터는 위→아래로 한 방향 의존한다. 상위 계층은 하위를 알지만 그 반대는 없다.

```
Control/                      FOC 전류제어: dq PI → SVPWM (← MCU 이식 대상 C 코어)
   ├─ current/ current_controller
   ├─ foc/     Clarke·Park·역변환·SVPWM
   └─ pid/     PI 제어기
   │
DAL/                          장치 추상화 (함수 포인터 주입)
   ├─ nvm vdc temp encoder gatedriver current  +  drivers.h
   │
mocks/ + Tests/               DAL별 mock 주입 단위 테스트
utils/crc/                    CRC-16/32
```

`APP/`, `Network/`, `SSL/`, `platform/`은 현재 빈 골격 디렉토리. 모터 플랜트 시뮬레이션(구 `model/` + Python UI)은 제거되었고, ROS2 기반으로 재작성 예정이다(아래 참조).

### 핵심 설계 패턴: DAL 함수 포인터 주입 (하드웨어 격리)

각 DAL 모듈(예: `encoder_t`)은 설정·상태 필드와 함께 `init`/`readRaw`/`deinit` 같은 함수 포인터를 구조체에 담는다. 상위 로직은 이 포인터만 호출하므로 하드웨어를 모른다. 테스트에서는 `mocks/`의 메모리 기반 구현을 바인딩하고, 실제 타깃에서는 레지스터 드라이버를 바인딩한다. **코어 코드는 불변.** 새 DAL을 만들 때 이 패턴(`pInstance` + 함수 포인터 + `fp_register_*` 전역)을 따른다.

### 데이터 흐름 (FOC 제어 한 사이클)

상전류(U·V·W)·로터각 θ·Vdc 입력 → `CurrentController_Update`(Clarke→Park→dq PI→역Park→SVPWM, `SVPWM_t` duty 반환) → duty를 게이트드라이버/플랜트에 인가. amplitude-invariant / power-invariant 컨벤션을 한 번 정하면 끝까지 통일할 것(토크 스케일 버그 방지).

### docs/ 3종 세트

모듈마다 `docs/Requirements/<mod>.md`(기능 사양) → `docs/Design/<mod>.md`(시퀀스/인터페이스) → `docs/Tests/<mod>.md`(테스트 분석)를 V-Model TDD 순서로 작성한다. 새 모듈은 이 세 문서를 함께 만든다.

### 모터 플랜트 시뮬레이션 (ROS2 트랙, 재작성 예정)

기존 C 플랜트 모델(`model/pmsm*.c`)과 Python ctypes UI는 제거되었다. 향후 시뮬레이션은 `docs/motor_plant_sim_plan.md` 설계대로 ROS2/RViz + lock-step 가상시간 + C++ `IMotorPlant` 인터페이스로 처음부터 구축한다. 드라이브 C 코어는 `DrivePort` 함수 포인터로 플랜트와 격리한다.

## 코딩 컨벤션 (`.agents/rules/` 강제)

- **명명**: 변수·함수 `camelCase`, 타입(struct/enum) `PascalCase` + `_t` 접미사, 매크로·상수 `UPPER_SNAKE_CASE`, 포인터는 `p` 접두사(`pEncoderInterface`).
- **서보 제어 접두/접미사**: 역할 접두사 `target`/`actual`/`cmd`/`err`/`limit`, 물리 단위 접미사 `Rad`/`RadSec`/`Rpm`/`Amp`/`Pulse`/`Deg`/`Mm` 등을 변수명에 명시한다(단위 혼선 = 오동작). 예: `targetIqAmp`, `actualVelocityRadSec`, `limitMaxSpeedRadSec`.
- **인덴트**: 공백 4칸.
- **함수 매개변수 4개 이하.** 초과 시 구조체로 묶는다(`PmsmStepInput_t` 처럼).
- **방어 코드 우선**: 모든 제어/공개 함수 도입부에서 파라미터·함수 포인터 `NULL` 검사를 최우선으로 한다.
- **이식성 (C 코어)**: 동적 할당(malloc/free) 금지, 모든 상태는 정적 구조체/스택. 드라이브 C 코어는 `float`로 통일(타깃 MCU 단정밀도 FPU). 코어에 OS/ROS/printf 의존성 유입 금지 — 로깅·I/O는 포트 콜백으로 분리. 시뮬 전용 플랜트(C++)만 정밀도 위해 double 허용.
- **파일 포맷**: `.h`/`.c` 모두 Doxygen 파일 헤더 블록(`@file @author @brief @version @date @copyright`) + 정해진 섹션 배너 주석(`Includes`, `Defines and Types`, `Macro`, `Global variables(external)`, `Global Functions`, `Private Functions`, `Private variables`) 순서를 따른다. 헤더는 `extern "C"` 가드 포함. 기존 파일을 템플릿으로 복사해 시작할 것.

## 개발 워크플로우

V-Model 기반 순차 TDD: Discovery → Requirements/Design(docs 작성) → TDD 구현(RED→GREEN→REFACTOR) → 품질/디버깅 → 검증. 상세는 `.agents/workflows/workflow.md`. 모든 기능은 테스트 선행 정의 후 최소 구현한다.
