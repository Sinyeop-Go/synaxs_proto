# 요구사항: 빌드 타깃 분리 (feat-build-separation)

## 1. 목적

이식 가능한 C 드라이브 코어와 시뮬 전용 C++/ROS 코드 사이의 경계를 **빌드 레벨에서 강제**한다. 코어에 ROS/C++ 의존성이 새어들면 빌드가 그 사실을 드러내야 한다(이식성 리트머스, `motor_plant_sim_plan.md` §1.5).

## 2. 범위

| 포함 | 제외 |
|------|------|
| `drive_core` 단일 C 정적 라이브러리화 (Control + DAL + utils) | 실제 plant/ros_node 소스 구현 (후속 피처) |
| 7개 단위 테스트가 `drive_core`를 링크하도록 전환 | ROS2 노드 코드 작성 |
| plant(C++)/ros_node(C++) 타깃 **가드 스캐폴딩** | IMotorPlant 인터페이스 정의 (`feat-imotorplant-iface`) |
| 단위 정책 문서(`docs/Design/units.md`) | |

## 3. 기능 요구사항

- **R1**: 이식 대상 순수 C 코드(Control/*, DAL/*, utils/crc)는 `drive_core` 하나의 정적 라이브러리로 빌드된다.
- **R2**: `drive_core`는 ROS·C++ 표준 라이브러리·OS 의존성을 포함하지 않는다(C11, 동적 할당 금지, float 코어).
- **R3**: 기존 7개 테스트(`nvm/vdc/temp/encoder/gatedriver/current/current_controller`)는 소스를 재나열하지 않고 `drive_core`를 링크한다. Mock은 테스트 전용이므로 라이브러리에 포함하지 않고 각 테스트가 직접 컴파일한다.
- **R4**: `FAST_CRC`(테이블 기반 CRC)는 `drive_core` 전역에 적용한다.
- **R5**: plant(C++)/ros_node(C++) 타깃은 **소스/ROS2 존재 시에만** 활성화되어, ROS2 미설치·소스 부재 환경에서도 코어 빌드·테스트가 항상 성공한다.

## 4. 비기능 요구사항

- **N1 (회귀 금지)**: 리팩토링 후에도 전체 테스트 47케이스가 100% 통과한다.
- **N2 (독립 빌드)**: `drive_core` 타깃이 ROS 없이 단독으로 빌드된다.

## 5. 인수 기준 (DoD)

- [ ] `cmake --build build --target drive_core` 단독 성공 (ROS 비의존 증명)
- [ ] `ctest` 47/47 통과 (회귀 없음)
- [ ] `cmake` 설정 시 plant/ros_node가 가드되어 에러 없이 "비활성화" 안내
- [ ] `docs/Design/build-separation.md`, `docs/Design/units.md` 작성
- [ ] `feature_list.json` 상태 갱신 + `claude-progress.md` 세션 기록
