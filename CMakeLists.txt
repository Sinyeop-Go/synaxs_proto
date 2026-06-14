cmake_minimum_required(VERSION 3.14)
project(sinaxis-proto-tests)

set(CMAKE_CXX_STANDARD 14)
set(CMAKE_C_STANDARD 11)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

include(FetchContent)
FetchContent_Declare(
  googletest
  URL https://github.com/google/googletest/archive/refs/tags/release-1.12.1.zip
)
set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)
FetchContent_MakeAvailable(googletest)

enable_testing()

include_directories(
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_CURRENT_SOURCE_DIR}/HAL
    ${CMAKE_CURRENT_SOURCE_DIR}/utils
    ${CMAKE_CURRENT_SOURCE_DIR}/Control
    ${CMAKE_CURRENT_SOURCE_DIR}/Control/foc
    ${CMAKE_CURRENT_SOURCE_DIR}/Control/pid
    ${CMAKE_CURRENT_SOURCE_DIR}/Control/current
)

# ──────────────────────────────────────────────────────────────
# drive_core : 이식 대상 순수 C 코어 (Control + DAL + utils)
#   - ROS/C++ 의존 0. MCU 펌웨어로 그대로 이식되는 경계.
#   - 테스트는 이 라이브러리를 링크해 "코어 독립 빌드"를 증명한다.
#   참고: docs/Design/build-separation.md, docs/Design/units.md
# ──────────────────────────────────────────────────────────────
add_library(drive_core STATIC
    Control/foc/foc.c
    Control/pid/pid.c
    Control/current/current_controller.c
    DAL/nvm/nvm.c
    DAL/vdc/vdc.c
    DAL/temp/temp.c
    DAL/encoder/encoder.c
    DAL/gatedriver/gatedriver.c
    DAL/current/current.c
    utils/crc/crc.c
)

target_include_directories(drive_core PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_CURRENT_SOURCE_DIR}/utils
    ${CMAKE_CURRENT_SOURCE_DIR}/utils/crc
    ${CMAKE_CURRENT_SOURCE_DIR}/Control
    ${CMAKE_CURRENT_SOURCE_DIR}/Control/foc
    ${CMAKE_CURRENT_SOURCE_DIR}/Control/pid
    ${CMAKE_CURRENT_SOURCE_DIR}/Control/current
    ${CMAKE_CURRENT_SOURCE_DIR}/DAL
    ${CMAKE_CURRENT_SOURCE_DIR}/DAL/nvm
    ${CMAKE_CURRENT_SOURCE_DIR}/DAL/vdc
    ${CMAKE_CURRENT_SOURCE_DIR}/DAL/temp
    ${CMAKE_CURRENT_SOURCE_DIR}/DAL/encoder
    ${CMAKE_CURRENT_SOURCE_DIR}/DAL/gatedriver
    ${CMAKE_CURRENT_SOURCE_DIR}/DAL/current
)

# 테이블 기반 CRC 전역 적용 (코어 공통)
target_compile_definitions(drive_core PRIVATE FAST_CRC)

include(GoogleTest)

# ──────────────────────────────────────────────────────────────
# 단위 테스트 (실행파일 7개)
#   각 테스트 = test_X.cpp + mocks/mock_X.c, 링크 = drive_core + gtest_main
#   Mock은 테스트 전용 하드웨어 가짜 구현이라 drive_core 에 넣지 않는다.
# ──────────────────────────────────────────────────────────────
add_executable(nvm_test Tests/test_nvm.cpp mocks/mock_nvm.c)
target_link_libraries(nvm_test drive_core gtest_main)
# nvm 테스트 코드가 FAST_CRC 정의를 참조할 경우 대비(보수적)
target_compile_definitions(nvm_test PRIVATE FAST_CRC)
gtest_discover_tests(nvm_test)

add_executable(vdc_test Tests/test_vdc.cpp mocks/mock_vdc.c)
target_link_libraries(vdc_test drive_core gtest_main)
gtest_discover_tests(vdc_test)

add_executable(temp_test Tests/test_temp.cpp mocks/mock_temp.c)
target_link_libraries(temp_test drive_core gtest_main)
gtest_discover_tests(temp_test)

add_executable(encoder_test Tests/test_encoder.cpp mocks/mock_encoder.c)
target_link_libraries(encoder_test drive_core gtest_main)
gtest_discover_tests(encoder_test)

add_executable(gatedriver_test Tests/test_gatedriver.cpp mocks/mock_gatedriver.c)
target_link_libraries(gatedriver_test drive_core gtest_main)
gtest_discover_tests(gatedriver_test)

add_executable(current_test Tests/test_current.cpp mocks/mock_current.c)
target_link_libraries(current_test drive_core gtest_main)
gtest_discover_tests(current_test)

# current_controller_test 는 mock 없이 코어 로직 직접 검증
add_executable(current_controller_test Tests/test_current_controller.cpp)
target_link_libraries(current_controller_test drive_core gtest_main)
gtest_discover_tests(current_controller_test)

# ──────────────────────────────────────────────────────────────
# motor_plant : 모터 물리 모델 인터페이스 (C++, 헤더 전용). 항상 제공.
#   IMotorPlant 추상 인터페이스 + 값 타입. 구체 모델(.cpp)은 아래 motor_plant_models.
#   참고: docs/Design/imotorplant.md
# ──────────────────────────────────────────────────────────────
add_library(motor_plant INTERFACE)
target_include_directories(motor_plant INTERFACE ${CMAKE_CURRENT_SOURCE_DIR}/plant)

# IMotorPlant 인터페이스 계약 테스트
add_executable(imotorplant_test Tests/test_imotorplant.cpp)
target_link_libraries(imotorplant_test motor_plant gtest_main)
gtest_discover_tests(imotorplant_test)

# 구체 모터 모델 (C++) — 소스가 생기면 활성화. feat-spmsm-model 등에서 등록.
#   (프로젝트 컨벤션: 글롭 미사용, 명시적 소스 목록)
set(PLANT_MODEL_SOURCES "")
if(PLANT_MODEL_SOURCES)
    add_library(motor_plant_models STATIC ${PLANT_MODEL_SOURCES})
    target_link_libraries(motor_plant_models PUBLIC motor_plant)
    message(STATUS "motor_plant_models: 활성화됨")
else()
    message(STATUS "motor_plant_models: 구현 모델 없음 — 인터페이스만 제공(feat-spmsm-model 에서 추가)")
endif()

# ──────────────────────────────────────────────────────────────
# ros_node : ROS2 C++ 래퍼. ROS2(ament) 발견 + 소스 존재 시에만 빌드.
#   ROS2 미설치 환경에서도 drive_core/테스트 빌드는 항상 녹색 유지.
#   feat-drive-node 에서 ros_node/ 아래 .cpp 등록 + ament 의존 추가.
# ──────────────────────────────────────────────────────────────
find_package(ament_cmake QUIET)
set(ROS_NODE_SOURCES "")
if(ament_cmake_FOUND AND ROS_NODE_SOURCES)
    message(STATUS "ros_node: ROS2 감지 + 소스 존재 — 빌드 활성화")
    # add_executable / ament_target_dependencies 는 feat-drive-node 에서 작성
else()
    message(STATUS "ros_node: 비활성화 (ament_cmake_FOUND='${ament_cmake_FOUND}', 소스 미정) — 코어 빌드는 계속")
endif()





