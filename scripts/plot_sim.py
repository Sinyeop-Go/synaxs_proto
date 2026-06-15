#!/usr/bin/env python3
"""시뮬 CSV(sim_runner 출력)를 읽어 파형을 그린다 — 디버깅 보조용.

사용법:
    ./build/sim_runner sim_output.csv      # 먼저 CSV 생성
    python3 scripts/plot_sim.py sim_output.csv

기본 경로는 sim_output.csv. 합격/불합격 검증은 단위 테스트(sim_loop_test)가 담당하며,
이 스크립트는 테스트 실패 시 파형(부호/커플링/진동)을 눈으로 추적하기 위한 손전등이다.
"""
import csv
import sys


def load_csv(path):
    """CSV를 {컬럼명: [값,...]} 로 읽어 반환."""
    columns = {}
    with open(path, newline="") as f:
        reader = csv.DictReader(f)
        fieldnames = reader.fieldnames or []
        for name in fieldnames:
            columns[name] = []
        for row in reader:
            for name in fieldnames:
                columns[name].append(float(row[name]))
    return columns


def main():
    csv_path = sys.argv[1] if len(sys.argv) > 1 else "sim_output.csv"

    try:
        import matplotlib.pyplot as plt
    except ImportError:
        print("matplotlib 미설치: pip install matplotlib", file=sys.stderr)
        return 1

    try:
        cols = load_csv(csv_path)
    except FileNotFoundError:
        print(
            f"CSV 없음: {csv_path}  (먼저 ./build/sim_runner {csv_path} 실행)",
            file=sys.stderr,
        )
        return 1

    t = cols.get("tSec", [])

    fig, axes = plt.subplots(3, 1, sharex=True, figsize=(9, 7))
    axes[0].plot(t, cols.get("mechAngleRad", []))
    axes[0].set_ylabel("theta_m [rad]")
    axes[1].plot(t, cols.get("mechVelocityRadSec", []), color="tab:orange")
    axes[1].set_ylabel("omega_m [rad/s]")
    axes[2].plot(t, cols.get("torqueNm", []), color="tab:green")
    axes[2].set_ylabel("T [N*m]")
    axes[2].set_xlabel("t [s]")
    for ax in axes:
        ax.grid(True)
    fig.suptitle(f"sim waveform - {csv_path}")
    fig.tight_layout()
    plt.show()
    return 0


if __name__ == "__main__":
    sys.exit(main())
