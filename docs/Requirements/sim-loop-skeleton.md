# Sim Loop Skeleton Requirements

## 1. 개요 (Overview)
ROS2 시뮬레이션 트랙(Phase 0)의 마지막 스캐폴딩으로, 모터 plant를 고정 dt로 한 스텝씩 전진시키며 상태를 기록하는 **고정 dt 틱 루프**와 그 기록을 CSV로 내보내는 유틸을 정의한다. 실제 모터 모델(SPMSM 등)과 FOC 드라이브 결선 이전에, **시뮬 데이터 파이프라인(틱 → 캡처 → CSV → 플롯)**을 먼저 세워 이후 모델/제어를 넣을 토대를 만든다.

## 2. 기능 요구사항 (Functional Requirements)

### 2.1 고정 dt 틱 루프 (`runSimLoop`)
- 고정 적분 스텝 `dtSec`로 `stepCount`회 반복한다(가변 스텝 금지 — 결정론·정확도 확보).
- 매 틱: ① 입력 제공자(`InputProvider`)로 그 틱의 인가 상전압(`PlantInput`)을 얻고 → ② `IMotorPlant::step(input, dtSec)`로 한 스텝 적분 → ③ 그 순간 스냅샷(`SimSample`: tSec/input/output)을 **메모리에 캡처** → ④ 가상시간을 `dtSec`만큼 전진.
- 루프 시작 시 `IMotorPlant::reset(params)`로 plant 상태를 초기화한다.
- **파일 I/O를 포함하지 않는다** — 캡처는 메모리(`std::vector<SimSample>`)에만 한다(단위 테스트 용이성).

### 2.2 CSV 내보내기 (`writeCsv`)
- 캡처된 `std::vector<SimSample>`를 받아 CSV 파일로 내보낸다: **헤더 1줄 + 샘플당 1줄**.
- 컬럼: `tSec, vUvolt, vVvolt, vWvolt, mechAngleRad, mechVelocityRadSec, iUamp, iVamp, iWamp, torqueNm`.
- 파일 열기 실패 시 `false` 반환(방어).

### 2.3 placeholder 플랜트 (`DummyPlant`)
- 실제 모델 부재 상태에서 파이프라인을 구동하기 위한 **임시** `IMotorPlant` 구현.
- 1차 기계 동역학만 모사: `J·dω/dt = T - B·ω - τ_load`, `dθ/dt = ω` (전자기 토크 T는 U상 전압에 비례한다고 가정한 개루프 데모용). 상전류는 0(실제 dq 전류는 `feat-pmsm-dq-core`).
- `feat-spmsm-model`에서 실제 PMSM dq 모델로 **교체**된다.

### 2.4 실행 entry (`sim_runner`) + 플롯 스크립트
- `sim_runner`: DummyPlant로 루프를 돌려 CSV를 출력하는 실행 파일(인자로 출력 경로, 기본 `sim_output.csv`).
- `scripts/plot_sim.py`: CSV를 읽어 θ_m·ω_m·T 파형을 그린다. **검증이 아니라 디버깅 보조**(테스트 실패 시 파형으로 원인 추적). matplotlib 미설치 시 안내 후 종료.

## 3. 비기능 요구사항 (Non-Functional Requirements)
- **ROS 무의존**: sim 하네스는 `motor_plant`(C++ 인터페이스)에만 의존하고 ROS2/ament에 의존하지 않는다. ROS 미설치 환경에서도 항상 빌드된다.
- **드라이브 코어 격리**: sim은 시뮬 전용 C++이며 `drive_core`(이식 대상 C)에 코드를 추가하지 않는다. `double` 정밀도 허용(`docs/Design/units.md`).
- **방어 코드**: `stepCount == 0`, `dtSec <= 0`, 무효 입력 제공자 시 빈 결과를 반환한다.
- **결정론**: 동일 입력·dt·plant면 N번 돌려도 동일 결과(이후 `feat-lockstep-clock`의 토대).

## 4. 의사결정 이력 (Decision Log)

### 4.1 캡처(루프)와 내보내기(writeCsv) 분리
- **결정**: 틱 루프는 메모리에만 캡처하고, CSV 파일 쓰기는 별도 함수(`writeCsv`)로 분리.
- **이유**: 루프 로직을 파일 I/O 없이 단위 테스트할 수 있게 함(요리와 설거지 분리). 테스트는 반환된 vector를 직접 검사.

### 4.2 개루프 스켈레톤 + placeholder 더미 플랜트
- **결정**: 실제 SPMSM 모델·FOC 드라이브 결선 이전에, 개루프(처방 입력) + 더미 플랜트로 파이프라인부터 구축.
- **대안**: plant 변환/모델(`feat-plant-transform`/`feat-spmsm-model`)을 먼저 구현.
- **이유**: 시각화·로깅 인프라를 일찍 확보해 이후 각 모델을 넣을 때마다 즉시 파형으로 확인(피드백 루프 단축). 더미는 `feat-spmsm-model`에서 교체.

### 4.3 시각화는 디버깅 보조, 검증은 단위 테스트
- **결정**: matplotlib 플롯은 정식 검증 게이트가 아니라 보조 도구. 합격/불합격은 gtest가 판정.
- **이유**: 테스트는 "숫자가 맞나", 플롯은 "모양이 맞나(부호·커플링·진동)". ROS 단계에서는 RViz(공간)+PlotJuggler(파형)로 대체.
