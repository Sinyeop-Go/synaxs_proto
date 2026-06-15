# IPMSM Model (Saliency via Parameters) Requirements

## 1. 개요 (Overview)
ROS2 시뮬 트랙 Phase 4. **새 물리 코드 없이** 매입형(IPMSM)을 추가한다. `PmsmPlant`(feat-spmsm-model)는 그대로 두고, `MotorParams`에서 Ld≠Lq(돌극)로만 바꾸면 토크식의 릴럭턴스 항 (3/2)P(Ld-Lq)·i_d·i_q 이 살아난다. 다형성은 코드가 아니라 **파라미터**로 실현됨을 입증한다. 모터 타입별 대표 파라미터를 `plant/motor_presets.hpp`에 모은다.

## 2. 기능 요구사항 (Functional Requirements)

### 2.1 파라미터 프리셋 (plant/motor_presets.hpp, 헤더 전용)
- `spmsmPreset()`: SPMSM 대표 파라미터(Ld=Lq, 릴럭턴스 0).
- `ipmsmPreset()`: IPMSM 대표 파라미터(Ld≠Lq, 돌극). Lq>Ld(전형적 매입형).
- 인자 없는 named 프리셋(함수 인자 4개 규약 회피 + 일관된 예시 모터).

### 2.2 다형성 계약 (같은 코드, 파라미터만 교체)
- `PmsmPlant`를 `ipmsmPreset()`로 `reset` 후 동일 구동 경로로 정상 거동(가속 등)해야 한다 — 코드 변경 없음.
- IPMSM 파라미터에서 릴럭턴스 토크가 0이 아니어야 한다: i_d≠0·i_q≠0 상태에서 토크가 λm·i_q 항만으로 설명되지 않고 (Ld-Lq)i_d·i_q 기여가 포함됨.

## 3. 비기능 요구사항 (Non-Functional Requirements)
- **무신규물리**: pmsm_dq/mechanical/plant_transform/pmsm_plant 코드 불변. 추가는 프리셋(데이터) + 테스트뿐.
- **정밀도**: double. 프리셋 값은 양의 물리값.
- **drive_core·ROS 무변경**.

## 4. 의사결정 이력 (Decision Log)

### 4.1 IPMSM = 파라미터, 코드/파일 없음
- **결정**: 새 모델 파일 없이 `MotorParams` 프리셋만 추가. SPMSM과 동일한 `PmsmPlant` 사용.
- **이유**: SPMSM/IPMSM/AFPM은 dq 수식 동일·파라미터만 차이. 다형성=파라미터(YAGNI). 릴럭턴스는 토크식에 이미 구현됨(Ld≠Lq면 자동 활성).

### 4.2 프리셋 위치 = plant/motor_presets.hpp (헤더 전용)
- **결정**: 테스트 헬퍼가 아니라 공유 헤더에. named 무인자 함수.
- **이유**: 테스트·sim_runner·향후 드라이브가 공유. 인자 없는 프리셋으로 4-인자 규약·단위 혼선 회피.
