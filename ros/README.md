# Sinaxis ROS2 시각화 데모 (RViz)

기존 시뮬(`SimBridge` + `PmsmPlant`, 모든 DAL 경유 FOC)을 ROS2 노드로 감싸 모터 회전을
RViz로 본다. 전류/속도/위치 3모드 지원. ROS2 **Jazzy** 기준.

## 1. 빌드 (colcon 불필요, 단독 CMake)

```bash
source /opt/ros/jazzy/setup.bash
cd ros
cmake -S . -B build && cmake --build build -j4
```

> 드라이브 C 코어·시뮬 소스를 그대로 링크한다(코어 불변). 코어 단위테스트는 상위
> `ctest`로 별도 검증(이 빌드는 시각화 전용).

## 2. 실행 (RViz)

WSLg(GUI) 필요. 프로젝트 루트에서:

```bash
source /opt/ros/jazzy/setup.bash

# 속도 모드: 15 rad/s 로 계속 회전
ros2 launch ros/launch/demo.launch.py mode:=velocity target:=15.0

# 위치 모드: 90°(1.5708 rad)로 이동 후 정지
ros2 launch ros/launch/demo.launch.py mode:=position target:=1.5708

# 전류 모드: i_q=1.0A 인가(가속)
ros2 launch ros/launch/demo.launch.py mode:=current target:=1.0
```

RViz 창에서 빨간 디스크 + 노란 팔이 회전한다. (헤드리스 확인은 `rviz:=false`)

## 3. 신호 파형 보기 (옵션)

```bash
# θ, ω, T, i_u, i_v, i_w 배열
ros2 topic echo /sinaxis/state
# 또는 rqt_plot / PlotJuggler 로 /sinaxis/state 플롯
```

## 구성

| 파일 | 역할 |
|------|------|
| `urdf/motor.urdf` | 회전관절 1개 모터 모형(베이스+로터+표식 팔) |
| `src/sinaxis_node.cpp` | SimBridge+PmsmPlant 구동 → `/joint_states`·`/sinaxis/state` 발행 |
| `launch/demo.launch.py` | robot_state_publisher + 노드 + rviz2 |
| `rviz/motor.rviz` | RViz 뷰(RobotModel + TF) |

## 검증(헤드리스 증거)

- velocity 15 → ω=14.99 수렴, 관절 연속 회전(TF 회전 확인)
- position 1.5708 → θ=1.5708 도달 후 ω≈0 정착
- `/joint_states` 50Hz 발행
