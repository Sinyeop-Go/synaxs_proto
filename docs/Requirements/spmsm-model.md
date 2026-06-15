# SPMSM Model (PMSM Plant Assembly) Requirements

## 1. 개요 (Overview)
ROS2 시뮬 트랙 Phase 4. 좌표변환(M1)·전기동역학(M2)·기계동역학(M3)을 한 틱으로 조립한 `IMotorPlant` 구현체 `PmsmPlant`(`plant/pmsm_plant`)를 정의한다. 첫 모델은 **SPMSM**(표면부착형, Ld=Lq → 릴럭턴스 토크 0). 같은 코드가 파라미터(Ld≠Lq)만 바꾸면 IPMSM/AFPM도 처리한다(다형성은 코드가 아니라 `MotorParams`로). placeholder `DummyPlant`를 대체할 실제 모델이다.

## 2. 기능 요구사항 (Functional Requirements)

### 2.1 IMotorPlant 구현 (한 틱 조립)
`PmsmPlant : public plant::IMotorPlant`. `step(input, dtSec)` 한 틱 순서:
```
1. 시작 시점 전기각 θ_e = electricalAngleRad(θ_m, P), ω_e = P·ω_m
2. 상전압 Uvw → clarke → park(θ_e) → v_dq
3. pmsmDqStep(v_dq, i_dq_prev, ω_e, dt) → i_dq_new + 토크 T
4. mechanicalStep(T, τ_load, dt) → ω_m_new, θ_m_new
5. i_dq_new → invPark(θ_e) → invClarke → 상전류 Uvw
6. PlantOutput(θ_m_new, ω_m_new, 상전류, T) 반환
```
- `reset(params)`: 파라미터 적용 + 내부 상태(i_dq, θ_m, ω_m) 0 초기화.
- `setLoadTorque(τ_load)`: 부하 토크 설정(기계 적분에 반영).

### 2.2 단일 전기각/단일 dt 컨벤션 (1-tick 처리)
- 한 틱 내 park(전압 입력)와 invPark(전류 출력)에 **동일한 시작 시점 θ_e**를 사용한다(자기일관). 회전자 전진은 다음 틱의 시작 각이 된다. 멀티레이트·substep·1-tick 지연 최적화는 `feat-discrete-timing`(M4)에서 다룬다.

### 2.3 SPMSM 특성
- Ld=Lq 파라미터 → 토크식의 릴럭턴스 항 (Ld-Lq)i_d·i_q = 0 → T=(3/2)P·λm·i_q.
- 모델 변형(IPMSM/AFPM)은 별도 파일 없이 `MotorParams`(Ld,Lq,λm 등) 차이로만 구분.

## 3. 비기능 요구사항 (Non-Functional Requirements)
- **정밀도/순수성**: double. 내부 상태는 멤버(동적 할당 없음). step은 결정론적.
- **조립만**: 물리 수식은 M1~M3 모듈 재사용. PmsmPlant는 배선(orchestration)만 — 새 물리식 도입 금지.
- **drive_core·ROS 무변경**. `plant/`에 신규 추가.

## 4. 의사결정 이력 (Decision Log)

### 4.1 조립체를 IMotorPlant 구현 1개로, 모델은 파라미터로
- **결정**: `PmsmPlant` 하나가 변환+전기+기계를 배선. SPMSM/IPMSM/AFPM은 파일 없이 `MotorParams` 프리셋.
- **이유**: PMSM dq 모델은 모든 변형이 수식 동일·파라미터만 차이. 코드 복제 불필요(다형성=파라미터).

### 4.2 단일 dt·단일 θ_e로 시작 (멀티레이트 보류)
- **결정**: 전기/기계를 같은 dt, park/invPark에 동일 θ_e(시작 시점)로 조립.
- **대안**: 전기 substep(전기 dt < 기계 dt) + invPark에 갱신 θ_e.
- **이유**: 먼저 정확한 배선·루프 폐쇄를 검증. dt 안정성·멀티레이트·1-tick 지연 최적화는 M4의 책임(분리).

### 4.3 sim_runner의 DummyPlant 교체는 드라이브 결합 단계로 연기
- **결정**: PmsmPlant는 본 단계에서 구현·단위 검증(테스트가 field-aligned 전압으로 구동). `sim_runner`의 개루프 데모는 DummyPlant 유지.
- **이유**: PmsmPlant를 루프에서 "제대로" 구동하려면 회전자 각 피드백 기반 구동(=드라이브/FOC)이 필요. 그 결합은 Phase 5(`feat-drive-core-c`)에서. 본 단계는 모델+계약 검증에 집중.
