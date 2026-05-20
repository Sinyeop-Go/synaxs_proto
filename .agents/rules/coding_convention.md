---
trigger: always_on
---

"""# Coding Convention: Embedded & Servo Control (camelCase)

## 1. 기본 원칙 (Basic Rules)
* **변수명 및 함수명**: 소문자로 시작하는 카멜 케이스(`camelCase`)를 사용합니다.
    * *Good:* `currentVelocity`, `targetPosition`, `isDriveReady`
* **상수 및 매크로**: 전체 대문자와 언더스코어(`UPPER_SNAKE_CASE`)를 사용합니다.
    * *Good:* `MAX_MOTOR_SPEED`, `ENCODER_PULSE_PER_REV`
* **구조체 및 클래스, 열거형(Enum)**: 대문자로 시작하는 파스칼 케이스(`PascalCase`)를 사용합니다.
    * *Good:* `ServoController`, `MotorStatus`
* **코드 인덴트(Indent)**: 탭 크기는 **4칸 공백(4 spaces)**을 사용합니다.
* **매개변수 개수** : 함수의 매개 변수 개수는 4개 이하만 가능 그 이상은 함수를 쪼개던지 아니면 변수를 구조체로 묶을 것
---

## 2. 임베디드 특화 변수 명명 규칙

### 2.1 하드웨어 및 레지스터 인터페이스
하드웨어 핀, 타이머, 레지스터 상태를 나타낼 때는 접두사/접미사를 활용해 물리적 연결을 명시합니다.
* **포인터 변수**: 변수명 앞에 `p`를 붙입니다. (`pBuffer`, `pTxData`)
* **레지스터/핀 상태**: `Pin`, `Reg` 등을 접미사로 붙입니다.
    * `faultPinStatus`: 모터 Fault 감지 핀의 상태
    * `controlRegValue`: 제어 레지스터 레벨의 값
* **휘발성 변수 (Volatile)**: 인터럽트 서비스 루틴(ISR)이나 하드웨어에 의해 값이 변하는 변수는 물리적 의미를 담아 명확히 표현합니다.
    * `isrTickCount`: 인터럽트 내에서 증가하는 카운트 변수

### 2.2 플래그(Flag) 및 상태 변수
상태를 나타내는 부울(Boolean) 변수는 `is`, `has`, `can` 등의 접두사를 사용합니다.
* `isDriveReady`: 서보 드라이브가 구동 준비 상태인지 여부
* `hasFaultOccurred`: 에러(Fault)가 발생했는지 여부
* `canInvertDirection`: 방향 반전이 가능한지 여부

---

## 3. 서보 모터 제어 특화 변수 규칙 (Servo Control Naming)

서보 제어에서는 **물리적 단위(Unit)**와 **제어 주체(Target, Actual, Command 등)**를 명확히 분리하는 것이 오동작을 막는 핵심입니다.

### 3.1 제어 단계/속성 접두사 (Control Prefixes)
변수의 역할(목표값, 현재 측정값 등)을 명확히 하기 위해 접두사를 통일합니다.

| 접두사 | 의미 | 설명 | 예시 |
| :--- | :--- | :--- | :--- |
| `target` | 목표 설정값 | 프로파일러나 상위에서 지령한 최종 목표 | `targetPosition`, `targetVelocity` |
| `actual` | 현재 측정값 | 센서(엔코더 등)를 통해 피드백된 실제 값 | `actualPosition`, `actualCurrent` |
| `cmd` (command) | 제어 출력값 | 연산 결과로 하드웨어(PWM 등)에 인가할 값 | `cmdTorque`, `cmdDutyCycle` |
| `err` (error) | 제어 오차 | 목표값과 현재값의 차이 ($e = target - actual$) | `errPosition`, `errVelocity` |
| `limit` | 임계값 | 시스템 보호를 위한 Max/Min 한계치 | `limitMaxVelocity`, `limitCurrentUpper` |

### 3.2 물리 단위 접미사 (Physical Unit Suffixes)
단위 변환 오류(예: Radian과 Degree, Pulse와 mm 간의 혼선)를 방지하기 위해 변수명 끝에 단위를 명시하는 것을 권장합니다.

| 접미사 | 물리 단위 | 예시 | 설명 |
| :--- | :--- | :--- | :--- |
| `Cnt` / `Pulse` | 엔코더 카운트 / 펄스 | `actualPositionCnt` | 단위 변환 전 원시 엔코더 값 |
| `Deg` | 도 (Degree) | `targetAngleDeg` | 각도 단위 |
| `Rad` | 라디안 (Radian) | `velocityRad` | 각속도 계산용 단위 |
| `Rpm` | 분당 회전수 | `actualVelocityRpm` | 모터 속도 표준 단위 |
| `Rps` | 초당 회전수 | `targetVelocityRps` | 제어 주기 내 연산용 단위 |
| `Mm` | 밀리미터 | `linearPositionMm` | 직동 기구부 변환 위치 |
| `Ma` / `A` | 밀리암페어 / 암페어 | `cmdCurrentMa` | 전류(토크) 제어 단위 |

---

## 4. 서보 제어 알고리즘 변수 예시 (PI/PID, CiA402 standard)

## 4.1 PID 제어기 변수 (PID Controller)
C
// 구조체 정의 예시
typedef struct {
    float gainKp;           // 비례 이득
    float gainKi;           // 적분 이득
    float gainKd;           // 미분 이득
    float integralErr;      // 적분 누적 오차
    float prevErr;          // 이전 주기 오차
    float limitOutput;      // 출력 제한(Saturation) 값
} PidController;

## 4.2 주요 제어 루프 변수 예시
targetPositionPulse: 상위(프로파일러)에서 생성된 목표 위치 (Pulse 단위)

actualPositionPulse: 엔코더 하드웨어 레지스터에서 읽어온 실제 위치 (Pulse 단위)

errPositionPulse: 위치 제어 오차 (targetPositionPulse - actualPositionPulse)

outVelocityRpm: 위치 제어기(P)의 출력이자 속도 제어기의 입력이 되는 속도 지령 값

cmdCurrentMa: 속도 제어기(PI)의 출력으로, 전류 제어기에 전달할 토크/전류 지령 값

## 4.3 모터 상태 및 안전 변수
isHomingComplete: 원점 복귀(Homing) 완료 여부

isServoOn: 인버터 스테이지 활성화 및 모터 통전 상태 여부

hasOverCurrentFault: 과전류 에러 발생 여부

hasInertiaMismatch: 관성 비매칭 에러 여부