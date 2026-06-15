# PMSM dq Dynamics Core Requirements

## 1. 개요 (Overview)
ROS2 시뮬 트랙 Phase 2(M2). PMSM의 **전기 동역학**(dq 좌표 전류 적분 + 전자기 토크)을 double 순수 함수로 정의한다. SPMSM/IPMSM 공통(파라미터 Ld,Lq 차이로 구분). 기계 동역학(`feat-mechanical-dynamics`)·`IMotorPlant` 결선(`feat-spmsm-model`)은 별개이며, 본 모듈은 전기 부분만 책임진다. 입출력 좌표변환은 `feat-plant-transform`(plant_transform) 사용을 전제한다.

## 2. 기능 요구사항 (Functional Requirements)

### 2.1 dq 전압 방정식 & 전류 적분 (motor convention, λm은 d축)
```
v_d = R·i_d + Ld·di_d/dt - ω_e·Lq·i_q
v_q = R·i_q + Lq·di_q/dt + ω_e·Ld·i_d + ω_e·λm
```
이를 미분에 대해 풀어 Forward Euler로 한 스텝 적분한다:
```
di_d/dt = (v_d - R·i_d + ω_e·Lq·i_q) / Ld
di_q/dt = (v_q - R·i_q - ω_e·Ld·i_d - ω_e·λm) / Lq
i_d[k+1] = i_d[k] + dt·di_d/dt
i_q[k+1] = i_q[k] + dt·di_q/dt
```
- `pmsmDqStep(input, params)`: 이전 i_dq + 인가 v_dq + ω_e + dt → 적분 후 i_dq + 토크 반환.
- ω_e = 전기 각속도 [rad/s] (= polePairs·ω_m, 유도는 호출측 책임).

### 2.2 전자기 토크식
```
T = (3/2)·P·(λm·i_q + (Ld - Lq)·i_d·i_q)
```
- `pmsmTorqueNm(currentState, params)`: dq 전류 → 토크. SPMSM(Ld=Lq)이면 릴럭턴스 항 0 → T=(3/2)P·λm·i_q.
- `pmsmDqStep`는 적분 후(신규) 전류로 토크를 계산해 함께 반환한다.

### 2.3 파라미터 & 방어
- 전기 파라미터는 `plant::MotorParams`(R=resistanceOhm, Ld=inductanceDhenry, Lq=inductanceQhenry, λm=fluxWb, P=polePairs)를 재사용한다(기계 필드는 무시).
- 방어: `Ld<=0` 또는 `Lq<=0` 또는 `dt<=0`이면 적분하지 않고 이전 상태를 그대로 반환(0 나눗셈 방지).

### 2.4 함수 인자 규약
- `pmsmDqStep` 인자가 4개를 초과하므로 입력을 `PmsmDqInput` 구조체로 묶는다(prevState/voltageDqVolt/omegaElecRadSec/dtSec).

## 3. 비기능 요구사항 (Non-Functional Requirements)
- **정밀도**: double(`docs/Design/units.md`). 순수 함수(상태·동적할당 없음).
- **단위 명시**: 전류 `Amp`, 전압 `Volt`, 각속도 `RadSec`, 토크 `Nm` 접미사.
- **컨벤션**: amplitude-invariant 전제(`feat-plant-transform`과 동일). 토크식의 3/2 계수는 amplitude-invariant dq에 정합.
- **drive_core·ROS 무변경**: `plant/`에 신규 추가만.

## 4. 의사결정 이력 (Decision Log)

### 4.1 전기 코어와 기계/모델 분리
- **결정**: dq 전기 동역학(전류 적분+토크)을 독립 모듈로. 기계 동역학(M3)·IMotorPlant 결선(SPMSM)은 별도.
- **이유**: 단일 책임. PMSM dq 방정식은 SPMSM/IPMSM 공통이고 파라미터만 다르므로, 전기 코어 하나가 모든 모델을 처리(다형성은 파라미터로). 모델별로 코드 복제 불필요.

### 4.2 회전자 클램프 1차 응답으로 검증
- **결정**: ω_e=0(회전자 클램프)에서 step 전압 인가 → i_d가 시정수 τ=Ld/R의 1차 응답(정상상태 v_d/R)을 따르는지 검증.
- **이유**: ω_e=0이면 dq가 디커플링되어 순수 RL 1차계가 됨 → 전기 시정수와 정상상태를 해석적으로 비교 가능(적분·방정식 정확성 입증).
