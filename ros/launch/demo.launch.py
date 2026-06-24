#!/usr/bin/env python3
"""Sinaxis 모터 시뮬 데모 런치 — robot_state_publisher + 드라이브 노드 + RViz + PlotJuggler.

사용:
  ros2 launch ros/launch/demo.launch.py mode:=velocity target:=20.0
  ros2 launch ros/launch/demo.launch.py mode:=position target:=3.14
  ros2 launch ros/launch/demo.launch.py mode:=current  target:=1.0
  ros2 launch ros/launch/demo.launch.py rviz:=false        # 헤드리스(RViz 없이)
  ros2 launch ros/launch/demo.launch.py plotjuggler:=false # 그래프 없이

RViz=모터 3D 회전, PlotJuggler=UVW 전류·위치·속도·토크 그래프(레이아웃 자동 로드).
"""
import os
from launch import LaunchDescription
from launch.actions import DeclareLaunchArgument, ExecuteProcess
from launch.conditions import IfCondition
from launch.substitutions import LaunchConfiguration
from launch_ros.actions import Node

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)                       # ros/
URDF = os.path.join(ROOT, "urdf", "motor.urdf")
RVIZ = os.path.join(ROOT, "rviz", "motor.rviz")
PJ_LAYOUT = os.path.join(ROOT, "plotjuggler", "sinaxis.xml")
NODE_BIN = os.path.join(ROOT, "build", "sinaxis_node")


def generate_launch_description():
    mode = LaunchConfiguration("mode")
    target = LaunchConfiguration("target")
    use_rviz = LaunchConfiguration("rviz")
    use_plotjuggler = LaunchConfiguration("plotjuggler")

    with open(URDF, "r") as f:
        robot_description = f.read()

    return LaunchDescription([
        DeclareLaunchArgument("mode", default_value="velocity",
                              description="current | velocity | position"),
        DeclareLaunchArgument("target", default_value="20.0",
                              description="지령값 (A / rad·s⁻¹ / rad)"),
        DeclareLaunchArgument("rviz", default_value="true"),
        DeclareLaunchArgument("plotjuggler", default_value="true"),

        Node(
            package="robot_state_publisher",
            executable="robot_state_publisher",
            parameters=[{"robot_description": robot_description}],
        ),

        ExecuteProcess(
            cmd=[NODE_BIN, "--ros-args",
                 "-p", ["mode:=", mode],
                 "-p", ["target:=", target]],
            output="screen",
        ),

        Node(
            package="rviz2",
            executable="rviz2",
            arguments=["-d", RVIZ],
            condition=IfCondition(use_rviz),
        ),

        # PlotJuggler — UVW 전류·위치·속도·토크 그래프. 레이아웃 자동 로드(-l) +
        # 스플래시 생략(-n). 레이아웃의 previouslyLoaded_Streamer 로 ROS2 스트리밍 자동 재개.
        Node(
            package="plotjuggler",
            executable="plotjuggler",
            arguments=["-n", "-l", PJ_LAYOUT],
            condition=IfCondition(use_plotjuggler),
        ),
    ])
