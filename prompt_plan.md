# 구현 계획: ROS2 시뮬레이션 설계 + 하네스 3종 파일

> 확정일: 2026-06-14 / 상태: 완료

## 결론
`motor_plant_sim_plan.md`의 Phase 0~6을 평면 feature 배열 + 의존성 그래프로 분해해 `feature_list.json`에 인코딩하고, `init.sh`(의존성→빌드→검증게이트→시작)와 `claude-progress.md`(세션 핸드오프)로 하네스를 재구축했다. 실제 ROS/C++ 소스는 다음 단계.

## 산출물 (3종, 프로젝트 루트)
- **feature_list.json**: 평면 구조 + 상태머신(todo/in_progress/done/blocked) + in_progress 단일 불변. done 7개(드라이브 코어) + ROS2 트랙 22개. 첫 todo = `feat-build-separation`(in_progress).
- **init.sh**: 4단계 `set -euo pipefail` 파이프라인. [1]의존성 확인/설치 [2]클린 빌드 [3]ctest 검증 게이트(실패 시 trap→중단) [4]시작(ROS launch 감지 or 안내).
- **claude-progress.md**: 진척 요약 + 세션 핸드오프 로그(2026-06-14 시드) + 작업 규약.

## ROS2 트랙 의존성 순서 (feature_list.json)
P0 빌드3분할/IMotorPlant/DrivePort/시뮬루프 → P1 plant 변환 → P2 dq코어/타이밍 → P3 기계+커플링 → P4 SPMSM→IPMSM→AFPM(옵션 BLDC) → P5 순수C 코어+캐스케이드+DS402+이식성 → P6 lock-step/clock+drive_node/plant_node+토픽+RViz+rosbag.

## 검증 증거
- feature_list.json: 29개 feature, 중복 id 0, in_progress 1개, 의존성 참조 무결, in_progress 의존성 충족 (python 검사 통과).
- init.sh: 전체 실행 exit 0, ctest 47/47 통과. 게이트 halt 모사: 검증 실패 시 [4/4] 시작 미도달 + exit 1 확인.

## 다음 단계 (이번 범위 밖)
1. `feat-build-separation`: CMake drive(C)/plant(C++)/ros-node(C++) 타깃 분리 (Design-First TDD).
2. `feat-imotorplant-iface`, `feat-driveport-iface`: 인터페이스 계약 코드 고정.
3. (권장) 구 하네스 규칙북 `.agents/harness/AGENTS.md` 복원 검토.

---

## 이전 계획 (2026-06-14, 완료): Python UI 시뮬레이션 + model/ 제거
`UI/`·`.venv/`·`model/`·`Tests/test_pmsm.cpp` 삭제 + `CMakeLists.txt`의 pmsm_sim_shared/pmsm_test/model 블록 제거 + CLAUDE.md 정합화. 드라이브 코어 불변. ctest 47/47 통과로 회귀 없음 확인.
