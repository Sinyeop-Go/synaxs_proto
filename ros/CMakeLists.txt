# 단독 CMake 빌드 (colcon 불필요). /opt/ros/jazzy source 후 cmake 실행.
#   기존 시뮬/드라이브 코어 소스를 그대로 링크해 ROS 노드로 감싼다.
cmake_minimum_required(VERSION 3.16)
project(sinaxis_viz CXX C)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_C_STANDARD 11)

find_package(rclcpp REQUIRED)
find_package(sensor_msgs REQUIRED)
find_package(std_msgs REQUIRED)

set(ROOT ${CMAKE_CURRENT_SOURCE_DIR}/..)

add_executable(sinaxis_node
    src/sinaxis_node.cpp
    # sim / plant (C++)
    ${ROOT}/sim/sim_bridge.cpp
    ${ROOT}/plant/pmsm_plant.cpp
    ${ROOT}/plant/pmsm_dq.cpp
    ${ROOT}/plant/mechanical.cpp
    ${ROOT}/plant/plant_transform.cpp
    # mocks (C)
    ${ROOT}/mocks/mock_current.c
    ${ROOT}/mocks/mock_encoder.c
    ${ROOT}/mocks/mock_vdc.c
    ${ROOT}/mocks/mock_temp.c
    ${ROOT}/mocks/mock_gatedriver.c
    # drive core (C, 이식 대상)
    ${ROOT}/APP/drive_core.c
    ${ROOT}/APP/drive_scheduler.c
    ${ROOT}/APP/drive_app.c
    ${ROOT}/APP/drive_ds402.c
    ${ROOT}/Control/foc/foc.c
    ${ROOT}/Control/pid/pid.c
    ${ROOT}/Control/current/current_controller.c
    ${ROOT}/DAL/current/current.c
    ${ROOT}/DAL/encoder/encoder.c
    ${ROOT}/DAL/vdc/vdc.c
    ${ROOT}/DAL/temp/temp.c
    ${ROOT}/DAL/gatedriver/gatedriver.c
)

target_include_directories(sinaxis_node PRIVATE
    ${ROOT}
    ${ROOT}/sim ${ROOT}/plant ${ROOT}/APP
    ${ROOT}/Control ${ROOT}/Control/foc ${ROOT}/Control/pid ${ROOT}/Control/current
    ${ROOT}/DAL ${ROOT}/DAL/current ${ROOT}/DAL/encoder ${ROOT}/DAL/vdc
    ${ROOT}/DAL/temp ${ROOT}/DAL/gatedriver
)

target_link_libraries(sinaxis_node
    rclcpp::rclcpp
    ${sensor_msgs_TARGETS}
    ${std_msgs_TARGETS}
)
