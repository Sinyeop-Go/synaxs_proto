# Requirements Specification: Current Controller Module

## 1. 개요 (Overview)
본 문서는 서보 드라이브 제어 시스템의 핵심인 FOC(Field Oriented Control) 전류 제어기(Current Controller) 모듈의 요구사항을 정의한다. 
본 모듈은 상위의 속도/위치 제어기 및 하위의 물리 하드웨어 드라이버 계층과 완전히 격리된 독립형 제어 구조로 설계된다. 모터의 3상 피드백 전류, 로터 전기각, DC 링크 전압 및 목표 전류 지령을 입력받아, 내부에 제어 출력 제한(Voltage Saturation) 및 적분기 윈드업 방지(Anti-windup) 기능이 탑재된 d/q축 PI 제어기와 SVPWM 연산을 통해 최종 3상 Duty Cycle을 출력한다.

---

## 2. 기능적 요구사항 (Functional Requirements)

### 2.1 제어기 입력 및 상태 관리 (Inputs & State Management)
- **REQ-FN-CC-01**: 전류 제어기는 구동을 위해 매 제어 주기마다 다음 데이터를 외부로부터 주입받아야 한다.
  - 목표 d축 및 q축 전류 ($I_d^*, I_q^*$) [단위: Ampere]
  - 3상 피드백 전류 ($I_u, I_v, I_w$) [단위: Ampere]
  - 로터 전기각 ($\theta_e$) [단위: Radian, 범위: $0 \sim 2\pi$]
  - DC 링크 전압 ($V_{dc}$) [단위: Volt]
  - 제어 샘플링 주기 ($T_s$) [단위: Second]
- **REQ-FN-CC-02**: 전류 제어기는 구동 상태(`CTRL_IDLE`, `CTRL_RUNNING`, `CTRL_FAULT` 등)를 가져야 하며, 비정상적 제어 파라미터나 상태 플래그 유입 시 비활성화 상태로 안전하게 전이될 수 있어야 한다.

### 2.2 FOC 순방향 변환 (Forward FOC Transformations)
- **REQ-FN-CC-03**: 입력받은 3상 피드백 전류($I_u, I_v, I_w$)를 Clarke 변환 식을 통해 고정좌표계 2상 전류인 $I_\alpha, I_\beta$로 변환해야 한다.
- **REQ-FN-CC-04**: Clarke 변환된 $I_\alpha, I_\beta$와 입력받은 로터 전기각($\theta_e$)을 Park 변환 식에 적용하여 회전자 좌표계 2상 전류인 $I_d, I_q$로 정방향 변환해야 한다.

### 2.3 PI 제어 및 전압 포화 제한 (PI Control with Saturation)
- **REQ-FN-CC-05**: d축 및 q축의 목표 전류와 측정 전류 간의 오차($e_d = I_d^* - I_d$, $e_q = I_q^* - I_q$)를 입력으로 하는 독립적인 PI 제어기를 탑재해야 한다.
- **REQ-FN-CC-06**: 제어기가 지령할 수 있는 출력 전압 한계는 인가되는 DC 링크 전압($V_{dc}$)에 의해 물리적으로 제한되므로, 출력 전압 상한값($V_{limit}$)을 수학적으로 계산하여 제한해야 한다.
  - 최대 제어 출력 전압 한계는 공간벡터 변조(SVPWM) 기법의 최대 선형 영역 전압인 $V_{limit} = \frac{V_{dc}}{\sqrt{3}}$ 이하로 가두어야 한다.
- **REQ-FN-CC-07**: 출력 한계값에 도달할 경우, 적분 오차가 무한히 누적되는 것을 방지하기 위해 PI 제어기 내부에 적분 제어 동작을 제한하는 **Anti-windup 알고리즘**을 내재해야 한다.

### 2.4 FOC 역방향 변환 및 SVPWM 출력 (Inverse FOC & SVPWM)
- **REQ-FN-CC-08**: PI 전류제어기의 출력인 d축 및 q축 전압 지령($V_d^*, V_q^*$)과 로터 전기각($\theta_e$)을 역 Park 변환 식에 적용하여 고정좌표계 전압 지령 $V_\alpha^*, V_\beta^*$로 역변환해야 한다.
- **REQ-FN-CC-09**: 역변환된 $V_\alpha^*, V_\beta^*$와 DC 링크 전압($V_{dc}$)을 이용하여 공간벡터 변조(SVPWM) 연산을 수행해야 한다.
- **REQ-FN-CC-10**: SVPWM 연산의 최종 결과물로 3상 Duty Cycle ($D_u, D_v, D_w$, 범위: `0.0f` ~ `1.0f`)를 구조체 형태로 출력해야 한다.

---

## 3. 비기능적 요구사항 (Non-Functional Requirements)

### 3.1 실시간성 및 연산 효율 (Performance & Real-time Constraints)
- **REQ-NF-CC-01**: 전류 제어 루프는 수십 kHz(예: 10kHz ~ 20kHz)의 고속 인터럽트 서비스 루틴(ISR) 내에서 실시간으로 호출되므로, 동적 메모리 할당(`malloc`/`free`)은 전면 금지하며 모든 상태는 정적으로 소유하거나 초기화 시점에 주입받아야 한다.
- **REQ-NF-CC-02**: MCU의 하드웨어 FPU를 적극 활용하고 연산 지연을 최소화하기 위해, 단정밀도 부동소수점(`float`) 데이터 타입과 연산 함수만을 사용해 설계되어야 한다.

### 3.2 안전성 및 견고성 (Safety & Reliability)
- **REQ-NF-CC-03**: 비정상적인 전압($V_{dc} \le 0.0f$)이 입력될 경우, 나누기 에러(Zero Division)를 방지하기 위한 예외 방어 코드를 포함해야 한다.
- **REQ-NF-CC-04**: 제어 초기화 및 리셋 시점에 적분 누적 오차(`integralErr`)와 이전 오차(`prevErr`) 등 모든 히스토리 상태 변수들이 안정적으로 `0.0f`로 클리어되어야 한다.

### 3.3 코딩 규칙 및 네이밍 표준 (Coding & Naming Standards)
- **REQ-NF-CC-05**: 모든 구조체 멤버 변수 및 함수 식별자는 소문자로 시작하는 `camelCase`를 엄격히 준수한다. (예: `targetCurrentId`, `actualCurrentIq`, `outDutyU`)
- **REQ-NF-CC-06**: 부울 플래그 변수는 `is`, `has`, `can` 등의 접두사를 사용한다. (예: `isControllerReady`, `hasAntiWindupTripped`)
- **REQ-NF-CC-07**: 전류 제어 알고리즘 특성상 발생할 수 있는 물리 단위의 혼선을 방지하기 위해 변수명 뒤에 물리 단위 접미사(예: `Amp`, `Rad`, `Vdc`, `Sec`)를 필히 표기한다.
- **REQ-NF-CC-08**: 헤더 파일 구조는 상위 주석, Header Guard, Includes, Defines, Types, Macro, Global Functions 등의 배치 순서를 엄격히 준수한다.
