# 설계: 빌드 타깃 분리 (feat-build-separation)

> 요구사항: `docs/Requirements/build-separation.md`

## 1. 타깃 구조

```
                ┌─────────────────────────────────────────┐
   gtest_main ─▶│  *_test (실행파일 7개)                   │
                │   test_X.cpp + mocks/mock_X.c            │
                └──────────────┬──────────────────────────┘
                               │ link
                ┌──────────────▼──────────────────────────┐
                │  drive_core (STATIC, 순수 C)             │  ← 이식 대상 경계
                │   Control/{foc,pid,current} + DAL/*      │
                │   + utils/crc   (FAST_CRC)               │
                └─────────────────────────────────────────┘

   motor_plant (C++)  ── 소스 생기면 활성화 (가드)
   ros_node    (C++)  ── ament_cmake 발견 + 소스 존재 시 활성화 (가드)
```

## 2. 타깃별 설계

### 2.1 `drive_core` (STATIC, C)
- **소스**: `Control/foc/foc.c`, `Control/pid/pid.c`, `Control/current/current_controller.c`, `DAL/{nvm,vdc,temp,encoder,gatedriver,current}/*.c`, `utils/crc/crc.c`
- **include**: `target_include_directories(... PUBLIC ...)`로 코어 헤더 경로를 공개 → 링크하는 테스트가 자동 상속
- **정의**: `target_compile_definitions(drive_core PRIVATE FAST_CRC)` — 테이블 기반 CRC 전역
- **불변**: ROS/C++ 헤더 비참조. C11. 이 라이브러리가 단독 빌드되면 이식성 경계 유지 증명.

### 2.2 테스트 (실행파일 7개)
- 각 테스트 = `Tests/test_X.cpp` + `mocks/mock_X.c`, 링크 = `drive_core` + `gtest_main`
- Mock은 하드웨어 측 가짜 구현(테스트 전용)이라 `drive_core`에 넣지 않고 테스트마다 직접 컴파일 → 코어는 실제 드라이버 로직만, 테스트가 mock을 함수 포인터로 주입
- `current_controller_test`는 mock 없이 `drive_core` + `gtest_main`만 링크
- `nvm_test`는 `FAST_CRC`를 테스트 타깃에도 유지(보수적, 테스트 코드가 정의를 참조할 경우 대비)

### 2.3 `motor_plant` (STATIC, C++) — 가드 스캐폴딩
```cmake
set(PLANT_SOURCES "")          # feat-imotorplant-iface 에서 plant/*.cpp 등록
if(PLANT_SOURCES)
    add_library(motor_plant STATIC ${PLANT_SOURCES})
endif()
```
- 소스 0이면 타깃 미생성(빈 라이브러리는 CMake 에러). 등록 시 자동 활성화. **글롭 미사용**(프로젝트 컨벤션 준수, 명시적 소스 목록).

### 2.4 `ros_node` (C++) — 가드 스캐폴딩
```cmake
find_package(ament_cmake QUIET)
set(ROS_NODE_SOURCES "")       # feat-drive-node 에서 ros_node/*.cpp 등록
if(ament_cmake_FOUND AND ROS_NODE_SOURCES)
    # add_executable + ament_target_dependencies (후속 피처)
else()
    message(STATUS "ros_node: 비활성화 — 코어 빌드는 계속")
endif()
```
- ROS2 미설치 시 `ament_cmake_FOUND`가 거짓 → 코어/테스트 빌드는 영향 없음(R5).

## 3. 마이그레이션 (회귀 가드)
1. `drive_core` 라이브러리 추가
2. 7개 테스트 블록을 `target_link_libraries(... drive_core gtest_main)`로 전환, 중복 소스 목록 제거
3. plant/ros_node 가드 블록 추가
4. `cmake --build build --target drive_core` 단독 빌드 확인
5. 전체 빌드 + `ctest` 47/47 확인

## 4. 위험 & 완화
| 위험 | 완화 |
|------|------|
| 단일 라이브러리 링크 시 미사용 DAL 심볼 유입 | 정적 라이브러리 아카이브 → 링커가 참조 객체만 추출. 무해. |
| `FAST_CRC` 전역화로 비-FAST 경로 회귀 | crc 사용처는 nvm뿐, 테이블 기반은 동등 결과·더 빠름. ctest로 검증. |
| `include_directories` 전역 잔재(`HAL` 등) | 본 작업 범위 밖 → 건드리지 않음(무해, 미존재 경로는 무시). |
