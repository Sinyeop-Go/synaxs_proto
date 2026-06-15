# Mechanical Dynamics Requirements

## 1. 개요 (Overview)
ROS2 시뮬 트랙 Phase 3(M3). 전자기 토크를 받아 회전자의 **기계 동역학**(각속도 ω_m, 기계각 θ_m)을 적분하고, 전기-기계 커플링(전기각 θ_e = P·θ_m)을 제공하는 double 순수 함수를 정의한다. 전기 코어(`feat-pmsm-dq-core`)가 토크를, 본 모듈이 운동을 담당한다. `IMotorPlant` 결선(전기+기계+변환 조립)은 `feat-spmsm-model`.

## 2. 기능 요구사항 (Functional Requirements)

### 2.1 회전 운동 방정식 & 적분 (Newton 회전 제2법칙)
```
J·dω_m/dt = T - B·ω_m - τ_load
dθ_m/dt   = ω_m
```
Semi-implicit Euler(ω 먼저 갱신 후 θ에 새 ω 사용 — 안정성):
```
ω_m[k+1] = ω_m[k] + dt·(T - B·ω_m[k] - τ_load) / J
θ_m[k+1] = θ_m[k] + dt·ω_m[k+1]
```
- `mechanicalStep(input, params)`: 이전 (θ_m, ω_m) + 토크 T + 부하 τ_load + dt → 적분 후 (θ_m, ω_m).

### 2.2 전기-기계 커플링 (전기각)
- `electricalAngleRad(mechAngleRad, polePairs)`: θ_e = P·θ_m 를 [0, 2π) 로 래핑해 반환(장시간 적분 시 sin/cos 정밀도 보호).

### 2.3 파라미터 & 방어
- `plant::MotorParams` 재사용: J=inertiaKgM2, B=frictionNms, P=polePairs.
- 방어: `J<=0` 또는 `dt<=0`이면 적분하지 않고 이전 상태 반환(0 나눗셈 방지).

### 2.4 함수 인자 규약
- `mechanicalStep` 인자 4개 초과 → `MechanicalInput` 구조체로 묶음(prevState/torqueNm/loadTorqueNm/dtSec).

## 3. 비기능 요구사항 (Non-Functional Requirements)
- **정밀도**: double. 순수 함수(상태·동적할당 없음).
- **단위 명시**: 각 `Rad`, 각속도 `RadSec`, 토크 `Nm`, 관성 `KgM2` 등 접미사.
- **drive_core·ROS 무변경**: `plant/`에 신규 추가만. 코어 무관.

## 4. 의사결정 이력 (Decision Log)

### 4.1 기계 코어를 독립 순수 함수로 분리
- **결정**: `pmsm_dq`와 대칭으로 `mechanicalStep`을 독립 모듈(`plant/mechanical`)로. SPMSM/IPMSM/AFPM 모델 파일은 만들지 않고(파라미터 차이만), `feat-spmsm-model`의 `IMotorPlant` 구현체가 변환+전기+기계를 조립.
- **이유**: 단일 책임·독립 단위 테스트. 기계 동역학은 전기 모델과 무관하게 토크만 받으면 동일.

### 4.2 Semi-implicit Euler
- **결정**: ω를 먼저 갱신하고 θ에 새 ω를 사용(semi-implicit/symplectic).
- **이유**: 같은 dt에서 explicit Euler보다 위상/에너지 보존이 안정적. DummyPlant와도 일관.

### 4.3 전기각 [0,2π) 래핑
- **결정**: θ_e = P·θ_m 를 fmod로 [0,2π) 래핑.
- **이유**: 장시간 적분 시 θ_m·P가 커져 cos/sin 인자 정밀도가 떨어지는 것 방지. 좌표변환(park) 입력으로 안전.
