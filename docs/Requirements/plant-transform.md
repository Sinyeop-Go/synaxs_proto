# Plant Transform (UVW↔dq) Requirements

## 1. 개요 (Overview)
ROS2 시뮬 트랙 Phase 1(M1). 모터 plant 내부에서 3상(UVW)과 회전좌표(dq) 사이를 오가는 좌표변환(Clarke/Park/InvPark/InvClarke)을 **double 정밀도**로 정의한다. plant는 드라이브의 거울상이라, 입력 상전압을 dq로 풀고(Clarke→Park) dq 전류를 상전류로 되돌린다(InvPark→InvClarke). 드라이브 코어(`Control/foc`, float)와 **동일한 amplitude-invariant 컨벤션**을 사용해 토크/전류 스케일을 통일한다.

## 2. 기능 요구사항 (Functional Requirements)

### 2.1 변환 함수 (double, namespace plant)
- `clarke(uvw) → αβ` : abc→αβ (amplitude-invariant).
- `park(αβ, thetaElecRad) → dq` : αβ→dq 회전(전기각 θ_e).
- `invPark(dq, thetaElecRad) → αβ` : dq→αβ 역회전.
- `invClarke(αβ) → uvw` : αβ→abc (amplitude-invariant, 균형 3상 출력).

### 2.2 컨벤션 통일 (드라이브 코어와 일치)
- amplitude(magnitude)-invariant 컨벤션을 사용한다(power-invariant 아님). 드라이브 코어 `FOC_Clark/Park/InvPark/InvClark`(float)과 동일한 스케일.
- 균형 3상 정현파(피크 A)를 전기각 θ_e로 변환 시 `(d,q)`가 회전과 무관한 **상수 DC**가 되며 그 크기는 피크 진폭 A와 일치해야 한다(amplitude-invariant 정의).
- 동일 입력에 대해 plant(double) 결과가 코어(float) 결과와 float 허용오차 내에서 일치해야 한다(컨벤션 일치 회귀).

### 2.3 왕복 무결성 (Round-trip)
- 균형 3상 입력에 대해 `clarke → invClarke`가 원본을 복원한다.
- 임의 αβ에 대해 `park(θ) → invPark(θ)`가 원본을 복원한다(여러 θ).
- 균형 3상 입력에 대해 `clarke → park(θ) → invPark(θ) → invClarke`가 원본을 복원한다.

## 3. 비기능 요구사항 (Non-Functional Requirements)
- **정밀도**: plant 전용 C++ → `double`(`docs/Design/units.md`). 코어는 float 유지(불변).
- **순수 함수**: 상태 없음(입력→출력만). 동적 할당 없음.
- **ROS·drive_core 코드 무변경**: 변환은 `plant/`에 신규 추가. 코어 `Control/foc`는 손대지 않는다(컨벤션 일치 테스트에서 참조만).
- **단위**: 각도 [rad](전기각), 전압 [V]·전류 [A]는 변환상 무차원적으로 동일 취급(좌표회전은 단위 불변).

## 4. 의사결정 이력 (Decision Log)

### 4.1 코어 재사용(B) 대신 plant용 double 재구현(A)
- **결정**: 기존 float `FOC_*`를 호출하지 않고 plant 전용 double 변환을 별도 구현(A).
- **대안(B)**: 코어 float 함수를 plant에서 호출.
- **이유**: plant는 시뮬 정확도를 위해 double로 통일(units.md). float 코어를 호출하면 다운캐스트로 정밀도 정책이 깨진다. 코어(float, MCU 이식)와 plant(double, 시뮬)는 의도적으로 분리된 경계. 컨벤션(amplitude-invariant)만 동일하게 맞춘다.

### 4.2 amplitude-invariant 컨벤션
- **결정**: 드라이브 코어와 동일한 amplitude-invariant 채택(`FOC_Clark` 구현으로 확정).
- **이유**: 컨벤션을 한 번 정해 끝까지 통일(CLAUDE.md) — 혼용 시 토크 스케일 버그. plant·드라이브가 같은 스케일을 써야 dq 전류·토크가 일관된다.

### 4.3 Clarke는 3입력 amplitude-invariant 형
- **결정**: plant clarke는 3상 전부를 쓰는 amplitude-invariant 형(`α=(2/3)(u-½v-½w)`, `β=(v-w)/√3`)을 사용.
- **참고**: 코어 `FOC_Clark`는 균형 가정 2입력 단축형(`α=a`, `β=(a+2b)/√3`). 균형 입력에서 두 형은 수학적으로 동일(컨벤션 일치 테스트로 입증). plant는 물리 truth이므로 균형을 가정하지 않는 3입력 형이 더 견고.
