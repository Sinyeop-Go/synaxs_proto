# Sim Loop Skeleton Design

## 1. 개요 (Overview)
고정 dt 틱 루프(`runSimLoop`) + CSV 내보내기(`writeCsv`) + placeholder `DummyPlant` + 실행 entry(`sim_runner`) + 플롯 스크립트의 구조와 인터페이스를 명세한다. 모두 `sim/` 디렉터리(시뮬 전용 C++)에 둔다.

## 2. 데이터 구조 (Data Structures)

### 2.1 SimSample — 한 틱 스냅샷
```cpp
struct SimSample {
    double             tSec = 0.0;   // 경과 가상시간 [s]
    plant::PlantInput  input;        // 그 틱에 인가한 상전압
    plant::PlantOutput output;       // step 후 피드백(각·속도·전류·토크)
};
```

### 2.2 InputProvider / SimConfig
```cpp
// 스텝 인덱스/시간 → 인가 상전압 (개루프 입력 처방)
using InputProvider = std::function<plant::PlantInput(unsigned stepIndex, double tSec)>;

struct SimConfig {
    unsigned stepCount = 0;   // 총 틱 수
    double   dtSec     = 0.0; // 고정 적분 스텝 [s]
};
```

## 3. API (sim/sim_loop.hpp)
```cpp
namespace sim {

// 고정 dt 틱 루프: 매 틱 input 주입 → plant.step → 스냅샷 캡처(메모리). 파일 I/O 없음.
//   시작 시 plant.reset(params). 무효 설정(stepCount==0 / dtSec<=0 / 빈 provider)이면 빈 vector.
std::vector<SimSample> runSimLoop(plant::IMotorPlant&       motorPlant,
                                  const plant::MotorParams& params,
                                  const SimConfig&          config,
                                  const InputProvider&      inputProvider);

// 캡처된 스냅샷을 CSV로 내보낸다(헤더 1줄 + 샘플당 1줄). 파일 열기 실패 시 false.
bool writeCsv(const std::vector<SimSample>& samples, const std::string& path);

}  // namespace sim
```
- CSV 헤더: `tSec,vUvolt,vVvolt,vWvolt,mechAngleRad,mechVelocityRadSec,iUamp,iVamp,iWamp,torqueNm`

## 4. placeholder 플랜트 (sim/dummy_plant.hpp)
`IMotorPlant`를 구현하는 헤더 전용 임시 모델. 1차 기계 동역학만:
```
T       = torquePerVolt · vU            // 개루프 데모용 가정 (실제 전자기 토크 아님)
dω/dt   = (T - B·ω - τ_load) / J        // J<=0 이면 J=1 로 방어
dθ/dt   = ω
i_uvw   = 0                              // 실제 dq 전류는 feat-pmsm-dq-core
```
`reset(params)`로 상태(θ,ω) 0 초기화 + params 보관. `feat-spmsm-model`에서 실제 PMSM dq 모델로 교체.

## 5. 실행 흐름 (Sequence)
```mermaid
sequenceDiagram
    participant R as sim_runner(main)
    participant L as runSimLoop
    participant P as DummyPlant(IMotorPlant)
    participant W as writeCsv

    R->>L: runSimLoop(plant, params, {stepCount,dtSec}, inputProvider)
    L->>P: reset(params)
    loop stepCount회
        L->>L: in = inputProvider(i, tSec)
        L->>P: step(in, dtSec)
        P-->>L: PlantOutput(θ,ω,i,T)
        L->>L: tSec += dtSec; samples.push_back({tSec,in,out})
    end
    L-->>R: vector<SimSample>
    R->>W: writeCsv(samples, path)
    W-->>R: true/false
    Note over R: scripts/plot_sim.py 로 파형 확인(선택)
```

## 6. 빌드 구조 (CMake)
- `sim_runner` (실행파일): `sim/sim_runner.cpp + sim/sim_loop.cpp`, 링크 `motor_plant`. 항상 빌드(ROS 무의존).
- `sim_loop_test` (gtest): `Tests/test_sim_loop.cpp + sim/sim_loop.cpp`, 링크 `motor_plant gtest_main`.
- include: `sim/`(sim_loop.hpp, dummy_plant.hpp) + `motor_plant` INTERFACE(plant/).

## 7. 단위 테스트 설계 (Test Strategy) — `Tests/test_sim_loop.cpp`
* **ProducesRequestedSampleCount**: stepCount 만큼 스냅샷이 캡처되는지.
* **TimeAdvancesByFixedDt**: i번째 tSec == (i+1)·dt (고정 스텝 전진).
* **DummyPlantAcceleratesUnderPositiveInput**: 양의 U상 전압 → 말미 ω>0, θ>0.
* **InvalidConfigReturnsEmpty**: stepCount==0 / dtSec<=0 → 빈 결과(방어).
* **WriteCsvCreatesHeaderAndRows**: writeCsv 후 파일 줄 수 == 샘플 수 + 1(헤더).
