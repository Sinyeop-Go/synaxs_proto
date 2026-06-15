# AFPM Model (Axial Flux PM via Parameters) Requirements

## 1. 개요 (Overview)
ROS2 시뮬 트랙 Phase 4. **새 물리 코드 없이** 축방향 자속(AFPM) 모터를 추가한다. dq 모델은 동일하므로 `MotorParams` 프리셋(`afpmPreset`)만 더해 같은 `PmsmPlant`가 수용함을 확인한다(인터페이스 무변경 입증). IPMSM과 동일 패턴.

## 2. 기능 요구사항 (Functional Requirements)
- `plant/motor_presets.hpp`에 `afpmPreset()` 추가: AFPM 대표 파라미터(축방향 자속 — 통상 극쌍수 많고 인덕턴스 낮은 경향). 인자 없는 named 프리셋.
- `PmsmPlant`를 `afpmPreset()`로 `reset` 후 동일 구동 경로로 정상 거동(가속) — 코드/인터페이스 변경 없음.
- 프리셋 값은 양의 물리값, SPMSM/IPMSM과 구별되는 파라미터.

## 3. 비기능 요구사항 (Non-Functional Requirements)
- **무신규물리**: pmsm_dq/mechanical/plant_transform/pmsm_plant 불변. 추가는 프리셋(데이터) + 테스트뿐.
- **정밀도**: double. drive_core·ROS 무변경.

## 4. 의사결정 이력 (Decision Log)

### 4.1 AFPM = 파라미터, 코드/파일 없음 (IPMSM과 동일)
- **결정**: 새 모델 파일 없이 `afpmPreset()` 추가. 같은 `PmsmPlant` 사용.
- **이유**: AFPM도 dq 동기기 — 수식 동일, 파라미터만 차이. 다형성=파라미터(YAGNI). BLDC만 사다리꼴 역기전력으로 별도 물리 필요(별건).
