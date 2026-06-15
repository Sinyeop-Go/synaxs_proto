# 요구사항: IMotorPlant 인터페이스 (feat-imotorplant-iface)

## 1. 목적

모든 모터 모델(SPMSM/IPMSM/AFPM/BLDC)이 공유하는 **고정 경계**를 코드로 못 박는다. 드라이브는 이 인터페이스만 보므로, 어떤 모터가 꽂혀도 드라이브 코드는 불변이다(`motor_plant_sim_plan.md` §1).

## 2. 범위

| 포함 | 제외 |
|------|------|
| C++ `IMotorPlant` 추상 인터페이스 | 구체 모델 구현(SPMSM 등 → `feat-spmsm-model`) |
| 값 타입: `MotorParams`, `PlantInput`, `PlantOutput` | dq 적분·기계 동역학 로직 |
| 인터페이스 계약 단위 테스트(가짜 plant) | ROS 노드 연결(`feat-drive-node`) |
| `motor_plant` INTERFACE 라이브러리 타깃 | DrivePort C 경계(`feat-driveport-iface`) |

## 3. 인터페이스 계약 (입출력 방향)

| 항목 | 방향 | 단위 |
|------|------|------|
| 3상 상전압 (U/V/W) | 드라이브 → plant | V |
| DC 링크 전압 | 드라이브 → plant | V (옵션) |
| 기계각 θ_m | plant → 드라이브 | rad |
| 기계 각속도 ω_m | plant → 드라이브 | rad/s |
| 3상 상전류 (U/V/W) | plant → 드라이브 | A |
| 전자기 토크 T | plant → 드라이브 | N·m (옵션) |

**파라미터 집합**: R(상저항), Ld, Lq(dq 인덕턴스), λm(영구자석 자속), P(극쌍수), J(관성), B(점성마찰), 기어비.

## 4. 기능 요구사항

- **R1**: `IMotorPlant`는 순수 가상 메서드 `reset(MotorParams)`, `step(PlantInput, dtSec) → PlantOutput`, `setLoadTorque(loadTorqueNm)`와 가상 소멸자를 갖는다.
- **R2**: `step()`은 `dtSec`(초) 동안 한 스텝 적분 후 피드백(`PlantOutput`)을 반환한다.
- **R3**: `reset()`은 파라미터를 적용하고 내부 상태(각·속도·전류)를 0으로 초기화한다.
- **R4**: 값 타입은 모두 SI 단위 + camelCase 단위 접미사 명명(`docs/Design/units.md`)을 따른다. 정밀도는 `double`(시뮬 전용 C++ 플랜트, units.md §2).
- **R5**: 이 인터페이스 하나로 SPMSM/IPMSM/AFPM/BLDC를 입출력 변경 없이 수용할 수 있어야 한다(다형성 계약).

## 5. 인수 기준 (DoD)

- [ ] `plant/imotorplant.hpp` 작성(인터페이스 + 3개 값 타입)
- [ ] 가짜 plant로 다형성 사용·상태 초기화·부하 토크 계약을 검증하는 테스트 통과
- [ ] `motor_plant` INTERFACE 라이브러리 + `imotorplant_test` 빌드, `ctest` 전체 통과(회귀 0)
- [ ] `feature_list.json` 상태 갱신 + `claude-progress.md` 기록
