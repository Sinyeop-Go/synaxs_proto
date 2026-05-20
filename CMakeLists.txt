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

# NVM DAL source files
set(NVM_SOURCES
    DAL/nvm/nvm.c
    utils/crc/crc.c
    mocks/mock_nvm.c
)

add_executable(
  nvm_test
  Tests/test_nvm.cpp
  ${NVM_SOURCES}
)

target_link_libraries(
  nvm_test
  gtest_main
)

# Add FAST_CRC definition to enable table-based CRC for better performance
target_compile_definitions(nvm_test PRIVATE FAST_CRC)

include(GoogleTest)
gtest_discover_tests(nvm_test)

# VDC DAL source files
set(VDC_SOURCES
    DAL/vdc/vdc.c
    mocks/mock_vdc.c
)

add_executable(
  vdc_test
  Tests/test_vdc.cpp
  ${VDC_SOURCES}
)

target_link_libraries(
  vdc_test
  gtest_main
)

gtest_discover_tests(vdc_test)

# Temp DAL source files
set(TEMP_SOURCES
    DAL/temp/temp.c
    mocks/mock_temp.c
)

add_executable(
  temp_test
  Tests/test_temp.cpp
  ${TEMP_SOURCES}
)

target_link_libraries(
  temp_test
  gtest_main
)

gtest_discover_tests(temp_test)

# Encoder DAL source files
set(ENCODER_SOURCES
    DAL/encoder/encoder.c
    mocks/mock_encoder.c
)

add_executable(
  encoder_test
  Tests/test_encoder.cpp
  ${ENCODER_SOURCES}
)

target_link_libraries(
  encoder_test
  gtest_main
)

gtest_discover_tests(encoder_test)

# GateDriver DAL source files
set(GATEDRIVER_SOURCES
    DAL/gatedriver/gatedriver.c
    mocks/mock_gatedriver.c
)

add_executable(
  gatedriver_test
  Tests/test_gatedriver.cpp
  ${GATEDRIVER_SOURCES}
)

target_link_libraries(
  gatedriver_test
  gtest_main
)

gtest_discover_tests(gatedriver_test)

# Current DAL source files
set(CURRENT_SOURCES
    DAL/current/current.c
    mocks/mock_current.c
)

add_executable(
  current_test
  Tests/test_current.cpp
  ${CURRENT_SOURCES}
)

target_link_libraries(
  current_test
  gtest_main
)

gtest_discover_tests(current_test)


# Current Controller source files
set(CURRENT_CONTROLLER_SOURCES
    Control/current/current_controller.c
    Control/foc/foc.c
    Control/pid/pid.c
)

add_executable(
  current_controller_test
  Tests/test_current_controller.cpp
  ${CURRENT_CONTROLLER_SOURCES}
)

target_link_libraries(
  current_controller_test
  gtest_main
)

gtest_discover_tests(current_controller_test)




