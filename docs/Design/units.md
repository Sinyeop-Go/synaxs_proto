# 단위 & 정밀도 정책 (전 모듈 공통)

> 단위 혼선은 서보 제어에서 곧 오동작이다. 모든 신규 코드는 이 정책을 따른다.
> 참고: `.agents/rules/coding_convention.md`(접미사 규칙), `motor_plant_sim_plan.md` §1.5(언어/정밀도).

## 1. 기준 단위계 (SI)

| 물리량 | 기준 단위 | 변수명 접미사 |
|--------|-----------|---------------|
| 각도 | 라디안 (rad) | `Rad` |
| 각속도 | 라디안/초 (rad/s) | `RadSec` |
| 회전속도 | 분당 회전 (rpm) | `Rpm` |
| 시간 | 초 (s) | `Sec` |
| 전류 | 암페어 (A) | `Amp` |
| 전압 | 볼트 (V) | `Volt` / `Vdc` |
| 토크 | 뉴턴미터 (N·m) | `Nm` |
| 위치(회전) | 펄스/카운트 | `Pulse` / `Cnt` |
| 위치(직선) | 밀리미터 (mm) | `Mm` |
| 인덕턴스 | 헨리 (H) | `Henry` |
| 저항 | 옴 (Ω) | `Ohm` |
| 자속 | 웨버 (Wb) | `Wb` |

- **내부 적분·제어 연산은 전부 SI(rad, s, A, V, N·m)로 수행.** rpm·deg·pulse는 입출력 경계에서만 변환.
- 역할 접두사(`target`/`actual`/`cmd`/`err`/`limit`)와 단위 접미사를 함께 표기: `targetIqAmp`, `actualVelocityRadSec`, `limitMaxSpeedRadSec`.

## 2. 정밀도 정책

| 구성요소 | 타입 | 이유 |
|----------|------|------|
| **drive_core** (Control, DAL, utils) | `float` | 타깃 MCU(STM32 G4/F4, TI C2000) 단정밀도 FPU. `double`은 SW 에뮬로 수십 배 느림. |
| **motor_plant** (C++ 시뮬 전용) | `double` 허용 | MCU 비탑재. 적분 정밀도 우선. |
| **ros_node** (C++ 래퍼) | `double`/메시지 타입 | rclcpp·표준 메시지 관례. 코어 호출 경계에서 float로 변환. |

## 3. 시간/적분 규약

- 적분 스텝 `dt`는 **초(s) 단위 float**. ms와 혼용 금지.
- 멀티레이트: plant tick ≥ 전류루프(16kHz, dt=62.5µs) ≥ 속도루프 ≥ 위치루프. 데시메이션 카운터로 분주.
- 적분 순서: 측정 → 제어 → 적분. 순서가 바뀌면 1-tick 지연이 생긴다.

## 4. 좌표 변환 컨벤션

- Clarke/Park는 **amplitude-invariant 또는 power-invariant 중 하나로 통일.** 혼용 시 토크 스케일이 틀어진다.
- 본 프로젝트 기준: **amplitude-invariant** (드라이브 `Control/foc`와 plant 변환 모두 동일 적용). 변경 시 이 문서를 먼저 갱신한다.
