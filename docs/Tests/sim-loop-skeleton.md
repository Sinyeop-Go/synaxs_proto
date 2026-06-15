# Unit Test Report (Sim Loop Skeleton)

## 1. 개요 (Overview)
ROS2 시뮬 트랙 Phase 0의 고정 dt 틱 루프(`runSimLoop`) + CSV 내보내기(`writeCsv`) + placeholder `DummyPlant`에 대한 TDD 단위 테스트 결과 보고서. 캡처(루프, 메모리)와 내보내기(CSV, 파일)를 분리해 루프 로직을 파일 I/O 없이 검증한다.

---

## 2. 테스트 환경 (Test Environment)
- **프레임워크**: Google Test (gtest)
- **빌드 시스템**: CMake / CTest (타깃 `sim_loop_test`)
- **테스트 대상**: `sim/sim_loop.cpp` (runSimLoop / writeCsv)
- **구동 모델**: `sim/dummy_plant.hpp` (placeholder, feat-spmsm-model 에서 교체)
- **의존**: `motor_plant`(C++ 인터페이스)만 — ROS 무의존

---

## 3. 단위 테스트 결과 요약 (Test Summary)
- **Total Tests**: 5
- **Passed**: 5 (100%)
- **Failed**: 0

TDD RED→GREEN 확인: 스텁 구현(빈 결과/`false`) 단계에서 4건 실패(RED) → 실제 구현 후 5건 전원 통과(GREEN). 전체 `ctest` 59/59 통과(54→59, 회귀 0).

---

## 4. 상세 테스트 항목 (Test Cases Details)

| 테스트 케이스 명 | 검증 목적 | 결과 |
| :--- | :--- | :--- |
| `ProducesRequestedSampleCount` | `stepCount`만큼 스냅샷이 메모리에 캡처되는지(틱 수 일치) | **PASS** |
| `TimeAdvancesByFixedDt` | i번째 스냅샷의 `tSec == (i+1)·dt` — 가상시간이 고정 dt로 일정 전진하는지 | **PASS** |
| `DummyPlantAcceleratesUnderPositiveInput` | 양의 U상 전압 인가 시 말미 ω>0, θ>0 — 루프가 plant를 실제로 구동하는지 | **PASS** |
| `InvalidConfigReturnsEmpty` | `stepCount==0` 또는 `dtSec<=0` 시 빈 결과 반환(방어 코드) | **PASS** |
| `WriteCsvCreatesHeaderAndRows` | `writeCsv` 후 파일 줄 수 == 샘플 수 + 1(헤더 1줄) | **PASS** |

---

## 5. 결론 (Conclusion)
고정 dt 틱 루프의 핵심 계약(틱 수 일치, 고정 시간 전진, plant 구동, 방어, CSV 내보내기)을 100% 검증했다. 시각화(`scripts/plot_sim.py`)는 검증 게이트가 아니라 디버깅 보조이며, 단위 테스트가 합격/불합격을 판정한다. DummyPlant는 placeholder이므로 실제 물리 정확도 검증은 `feat-plant-transform` / `feat-pmsm-dq-core` / `feat-spmsm-model` 단계에서 수행한다.
