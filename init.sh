#!/usr/bin/env bash
#
# init.sh - sinaxis-proto 자가 검증 파이프라인
#
# 한 번에: [1] 의존성 설치/확인  [2] 빌드  [3] 검증(게이트)  [4] 시작
# 검증(ctest) 실패 시 즉시 멈춘다. 새 세션은 작업 전 무조건 이 스크립트를 통과시킨다.
#
# [1] 단계에서 ROS2(ros-jazzy-desktop)가 없으면 자동 설치 후 검증한다.
# ROS2 설치 또는 검증이 실패하면 전체 파이프라인을 중단한다(hard gate).
#
# 사용법:
#   ./init.sh            # 전체 파이프라인 (deps -> build -> verify -> start)
#   ./init.sh --no-start # 검증까지만 (start 단계 생략)
#
set -euo pipefail

# --- ANSI 색상 ---
GREEN='\033[0;32m'
RED='\033[0;31m'
YELLOW='\033[0;33m'
CYAN='\033[0;36m'
NC='\033[0m'

banner()  { echo -e "\n${CYAN}=== $* ===${NC}"; }
ok()      { echo -e "${GREEN}[OK]${NC} $*"; }
warn()    { echo -e "${YELLOW}[WARN]${NC} $*"; }
fail()    { echo -e "${RED}[FAIL]${NC} $*" >&2; }

# 검증 실패 시 어느 단계에서 멈췄는지 알린다.
trap 'fail "파이프라인이 실패하여 중단되었습니다 (line $LINENO). 위 로그를 확인하세요."' ERR

# ──────────────────────────────────────────────────────────────
# ROS2 자동 설치 (ros-<distro>-desktop) — Ubuntu 한정.
# 호출측 set -e 와 결합해 어느 단계든 실패 시 전체 파이프라인을 중단한다(hard gate).
# 설치 성공 시 전역 ROS2_DISTRO 에 distro 이름을 남긴다.
# ──────────────────────────────────────────────────────────────
install_ros2() {
  local codename distro sudo_cmd ros_apt_ver
  codename="$(. /etc/os-release && echo "${VERSION_CODENAME:-}")"
  case "$codename" in
    noble) distro=jazzy  ;;   # Ubuntu 24.04 LTS
    jammy) distro=humble ;;   # Ubuntu 22.04 LTS
    *) fail "ROS2 자동 설치 미지원 OS codename='$codename'. 수동 설치 필요: https://docs.ros.org"; return 1 ;;
  esac
  ROS2_DISTRO="$distro"

  command -v apt-get >/dev/null 2>&1 || { fail "apt-get 부재 — ROS2 자동 설치 불가(Ubuntu 아님?)"; return 1; }
  sudo_cmd=""
  [[ "$(id -u)" -ne 0 ]] && sudo_cmd="sudo"

  warn "ROS2 ${distro} desktop 설치를 시작합니다 (수백 MB~GB 다운로드, sudo 권한 필요)"

  # 1) 로케일(UTF-8) — ROS2 공식 권장 선행 단계
  $sudo_cmd apt-get update
  $sudo_cmd apt-get install -y locales
  $sudo_cmd locale-gen en_US en_US.UTF-8
  $sudo_cmd update-locale LC_ALL=en_US.UTF-8 LANG=en_US.UTF-8
  export LANG=en_US.UTF-8

  # 2) universe 저장소 + 필수 도구
  $sudo_cmd apt-get install -y software-properties-common curl
  $sudo_cmd add-apt-repository -y universe

  # 3) ros2-apt-source 패키지 (2024+ 공식 신규 방식 — GPG 키/리포 자동 구성)
  ros_apt_ver="$(curl -s https://api.github.com/repos/ros-infrastructure/ros-apt-source/releases/latest \
                  | grep -F '"tag_name"' | awk -F'"' '{print $4}')"
  [[ -n "$ros_apt_ver" ]] || { fail "ros-apt-source 최신 버전 조회 실패(네트워크/GitHub API 제한)"; return 1; }
  curl -L -o /tmp/ros2-apt-source.deb \
    "https://github.com/ros-infrastructure/ros-apt-source/releases/download/${ros_apt_ver}/ros2-apt-source_${ros_apt_ver}.${codename}_all.deb"
  $sudo_cmd apt-get install -y /tmp/ros2-apt-source.deb
  $sudo_cmd apt-get update

  # 4) desktop 메타패키지(rclcpp + RViz2 + rqt + demo) 설치
  $sudo_cmd apt-get install -y "ros-${distro}-desktop"
  ok "ros-${distro}-desktop 설치 완료"
}

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
cd "$ROOT_DIR"

RUN_START=1
[[ "${1:-}" == "--no-start" ]] && RUN_START=0

# ──────────────────────────────────────────────────────────────
# [1/4] DEPENDENCIES — 빌드 도구 확인, 없으면 설치 시도(가능할 때만)
# ──────────────────────────────────────────────────────────────
banner "[1/4] 의존성 확인 및 설치"

# apt가 있고 sudo 사용 가능할 때만 자동 설치를 시도한다.
APT_INSTALL=""
if command -v apt-get >/dev/null 2>&1; then
  if [[ "$(id -u)" -eq 0 ]]; then
    APT_INSTALL="apt-get install -y"
  elif command -v sudo >/dev/null 2>&1; then
    APT_INSTALL="sudo apt-get install -y"
  fi
fi

# (도구 실행커맨드, apt 패키지명) 쌍
need_tool() {
  local cmd="$1" pkg="$2"
  if command -v "$cmd" >/dev/null 2>&1; then
    ok "$cmd 발견 ($("$cmd" --version 2>/dev/null | head -1))"
    return 0
  fi
  warn "$cmd 미발견 — 설치 시도: $pkg"
  if [[ -n "$APT_INSTALL" ]]; then
    $APT_INSTALL "$pkg"
    command -v "$cmd" >/dev/null 2>&1 && { ok "$cmd 설치 완료"; return 0; }
  fi
  fail "$cmd 을(를) 설치할 수 없습니다. 수동 설치 후 다시 실행하세요: $pkg"
  return 1
}

need_tool cmake  cmake
need_tool g++    g++
need_tool gcc    gcc
need_tool make   make

# CMake 최소 버전(3.14) 확인
CMAKE_VER="$(cmake --version | head -1 | grep -oE '[0-9]+\.[0-9]+(\.[0-9]+)?' | head -1)"
if [[ -n "$CMAKE_VER" ]]; then
  REQUIRED="3.14"
  LOWEST="$(printf '%s\n%s\n' "$REQUIRED" "$CMAKE_VER" | sort -V | head -1)"
  [[ "$LOWEST" == "$REQUIRED" ]] && ok "CMake $CMAKE_VER (>= $REQUIRED)" \
    || { fail "CMake $CMAKE_VER < $REQUIRED 필요"; exit 1; }
fi

# ROS2 — 부재 시 desktop 설치 후 검증. 설치/검증 실패 시 전체 중단(hard gate).
HAVE_ROS2=0
ROS2_DISTRO=""

# 이미 설치돼 있으면 setup.bash 를 소싱해 ros2 를 PATH 에 올린다.
# (ROS 의 ament/colcon setup 은 미정의 변수를 참조하므로 소싱 동안 set -u 를 잠시 해제)
for _ros_setup in /opt/ros/*/setup.bash; do
  if [[ -f "$_ros_setup" ]]; then
    set +u; source "$_ros_setup"; set -u
    break
  fi
done

if command -v ros2 >/dev/null 2>&1; then
  ok "ROS2 발견 (${ROS_DISTRO:-unknown distro}) — ROS 트랙 사용 가능"
  HAVE_ROS2=1
else
  warn "ROS2 미발견 — 설치를 진행합니다 (ros-jazzy-desktop)"
  install_ros2   # 실패 시 set -e + trap 으로 즉시 중단

  # 설치 검증: 새로 깔린 setup 을 소싱하고 ros2 가 실제 동작하는지 확인
  set +u; source "/opt/ros/${ROS2_DISTRO}/setup.bash"; set -u
  command -v ros2 >/dev/null 2>&1 || { fail "ROS2 설치 후에도 ros2 명령을 찾을 수 없습니다 — 검증 실패"; exit 1; }
  echo -e "    ros2 위치: $(command -v ros2)"
  ros2 pkg list >/dev/null 2>&1 || { fail "ros2 동작 검증 실패 (ros2 pkg list)"; exit 1; }
  ok "ROS2 설치/검증 완료 (${ROS_DISTRO:-$ROS2_DISTRO})"
  HAVE_ROS2=1
fi

# 선택적 ROS 시각화 도구 — best-effort(실패해도 파이프라인 계속, 하드게이트 아님).
# PlotJuggler: /sinaxis/* 토픽(UVW 전류·위치·속도·토크) 시계열 그래프.
#   실행: ros2 run plotjuggler plotjuggler  (Streaming → ROS2 Topic Subscriber)
if [[ "$HAVE_ROS2" -eq 1 && -n "$APT_INSTALL" ]]; then
  _ros_distro="${ROS_DISTRO:-jazzy}"
  if ros2 pkg prefix plotjuggler >/dev/null 2>&1; then
    ok "PlotJuggler 발견 (그래프 도구)"
  else
    warn "PlotJuggler 미발견 — 설치 시도: ros-${_ros_distro}-plotjuggler-ros"
    if $APT_INSTALL "ros-${_ros_distro}-plotjuggler-ros"; then
      ok "PlotJuggler 설치 완료 — ros2 run plotjuggler plotjuggler"
    else
      warn "PlotJuggler 설치 실패(네트워크/리포) — 그래프 없이 진행. 수동: sudo apt install ros-${_ros_distro}-plotjuggler-ros"
    fi
  fi
fi

# GoogleTest 는 CMake FetchContent 가 빌드 시 자동 다운로드(별도 설치 불필요)
ok "GoogleTest: CMake FetchContent 로 자동 획득"

# ──────────────────────────────────────────────────────────────
# [2/4] BUILD — 캐시 오염 방지 위해 매번 클린 재구성
# ──────────────────────────────────────────────────────────────
banner "[2/4] 빌드 (클린 재구성)"
rm -rf build
cmake -S . -B build
cmake --build build -j"$(nproc 2>/dev/null || echo 4)"
ok "빌드 성공"

# ──────────────────────────────────────────────────────────────
# [3/4] VERIFY — ctest 게이트. 실패하면 여기서 멈춘다(set -e).
# ──────────────────────────────────────────────────────────────
banner "[3/4] 검증 (ctest) — 실패 시 중단"
ctest --test-dir build --output-on-failure
ok "전체 테스트 통과 — 검증 게이트 통과"

# ──────────────────────────────────────────────────────────────
# [4/4] START — 검증 통과 후에만 실행. 런타임 앱이 있으면 시작.
# ──────────────────────────────────────────────────────────────
if [[ "$RUN_START" -eq 0 ]]; then
  banner "검증까지 완료 (--no-start)"
  exit 0
fi

banner "[4/4] 시작"
if [[ "$HAVE_ROS2" -eq 1 ]] && ls launch/*.launch.py >/dev/null 2>&1; then
  warn "ROS2 launch 파일 감지 — 실행: ros2 launch"
  exec ros2 launch launch/*.launch.py
else
  ok "현재 실행할 런타임 앱이 없습니다(ROS2 노드 미구현)."
  echo -e "    다음 구현 대상: ${CYAN}feature_list.json${NC} 의 in_progress 피처"
  echo -e "    핸드오프 로그:   ${CYAN}claude-progress.md${NC}"
fi
