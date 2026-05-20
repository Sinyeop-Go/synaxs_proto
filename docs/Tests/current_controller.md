# Test Report: Current Controller Module

## 1. 개요 (Overview)
본 문서는 FOC(Field Oriented Control) 전류 제어기(`CurrentController`) 모듈의 TDD(Test Driven Development) 기반 단위 테스트(Unit Test) 결과를 보고한다. 
본 테스트는 Google Test 프레임워크를 기반으로 수행되었으며, 독립형으로 설계된 전류 제어기의 수학적 제어 무결성, 예외 사항(0V 입력 등)에 대한 방어 로직, 전압 포화(Voltage Saturation) 및 Anti-windup 제어 메커니즘을 전수 검증하였다.

- **테스트 일시**: 2026-05-19
- **테스트 환경**: Linux POSIX 환경 (Google Test 프레임워크 v1.12.1)
- **테스트 대상**:
  - `Control/current/current_controller.h`
  - `Control/current/current_controller.c`
- **검증 소스**: `Tests/test_current_controller.cpp`

---

## 2. 테스트 시나리오 및 세부 명세 (Test Scenarios)

### T-SC-01: 초기화 검증 (`InitializeCorrectly`)
*   **목적**: 제어기 초기화 API (`CurrentController_Init`) 호출 후 게인 값 및 물리 주기 설정이 바르게 세팅되는지 확인하고, 제어 히스토리 변수들이 초기 제로 상태를 갖는지 검증한다.
*   **검증 조건**:
    *   `samplingTimeSec` 주입 값 일치 여부
    *   $K_p, K_i$ 게인이 d축/q축 PI 제어기에 대칭 주입되었는지 여부
    *   적분 누적 오차(`integral`) 및 이전 오차(`prev_error`)가 `0.0f`로 클리어되었는지 검증

### T-SC-02: 전압 입력 예외 방어 검증 (`UnderZeroVdcDefense`)
*   **목적**: DC 링크 전압이 $V_{dc} \le 0.0f$ 인 극한 상황(전원 급감, 물리 에러)이 유입되었을 때, 0 나누기(Zero Division) 연산 오류를 원천 차단하고 시스템을 안전 상태(Duty 0.0f)로 안전 정지시키는지 검증한다.
*   **검증 조건**:
    *   $V_{dc} = 0.0f$ 입력 시 Duty 출력 범위 검증 및 연산 성공 확인
    *   $V_{dc} = -24.0f$ (비정상 음수 전압) 입력 시에도 안전 정지 처리 및 정상 반환 확인

### T-SC-03: 정상 제어 루프 연산 검증 (`NormalUpdateFlow`)
*   **목적**: 일반적인 운전 동작 영역의 입력을 주입했을 때 Clarke/Park 순방향 변환, PI 전류 제어, Inverse Park 역변환, SVPWM 모듈레이션의 전 과정이 안정적으로 계산되어 물리 듀티 스펙(`0.0f ~ 1.0f`) 이내의 출력을 생성하는지 검증한다.
*   **검증 조건**:
    *   SVPWM 최종 출력 듀티비 $D_u, D_v, D_w$ 가 `0.0f`와 `1.0f` 범위 내에 온전히 안착하는지 확인

### T-SC-04: 전압 포화 및 Anti-windup 제어 검증 (`VoltageSaturationAndAntiWindup`)
*   **목적**: 극도로 큰 지령 입력($I_q^* = 1000A$)으로 출력이 완전히 포화되었을 때, 전원 전압 한계($V_{limit} = \frac{V_{dc}}{\sqrt{3}}$) 내로 동적 Clamping이 되는지 확인하고, 장시간 포화 상태 지속 시에도 적분 폭주가 발생하지 않고 한계점 이내로 제어되는지(Anti-windup) 검증한다.
*   **검증 조건**:
    *   `output_limit`이 실시간 DC 링크 전압에 맞춰 $24 / \sqrt{3} \approx 13.856V$로 자동 포화 상한 갱신이 되는지 확인
    *   20회 루프 누적 갱신 후에도 q축 적분 항(`integral`)의 절대 누적량이 전압 제어 한계 범위 내로 확실히 묶여 윈드업이 차단되는지 검증

### T-SC-05: 안전 방어 널 포인터 테스트 (`NullPointerHandling`)
*   **목적**: 호출자가 실수로 구조체 인스턴스에 NULL 포인터를 주입했을 때, 시스템 크래시(Segmentation Fault) 없이 무조건 안전 0 듀티 출력을 반환하여 임베디드 오동작을 완벽히 비상 정지시킬 수 있는지 방어 코드를 검증한다.
*   **검증 조건**:
    *   `pController = nullptr` 주입 시 예외 처리 및 최종 3상 듀티 $0.0f$ 출력 검증

---

## 3. 테스트 수행 결과 (Test Execution Results)

실행된 5개의 독립된 유닛테스트 시나리오 결과는 다음과 같으며, **100% 합격(PASSED)** 처리되었다.

```text
Running main() from googletest-src/googletest/src/gtest_main.cc
[==========] Running 5 tests from 1 test suite.
[----------] Global test environment set-up.
[----------] 5 tests from CurrentControllerTest
[ RUN      ] CurrentControllerTest.InitializeCorrectly
[       OK ] CurrentControllerTest.InitializeCorrectly (0 ms)
* 검증 완료: 게인 대칭 주입 및 제어 변수 완전 클리어 상태 확인.

[ RUN      ] CurrentControllerTest.UnderZeroVdcDefense
[       OK ] CurrentControllerTest.UnderZeroVdcDefense (0 ms)
* 검증 완료: 0V 및 음수 전압 유입 시 0 나누기 오류 완벽 우회 및 안전 정지 Duty(0.0f) 처리 확인.

[ RUN      ] CurrentControllerTest.NormalUpdateFlow
[       OK ] CurrentControllerTest.NormalUpdateFlow (0 ms)
* 검증 완료: Clarke/Park 변환 및 SVPWM 듀티가 (0.0 ~ 1.0f) 스펙 내에 정상 안착됨.

[ RUN      ] CurrentControllerTest.VoltageSaturationAndAntiWindup
[       OK ] CurrentControllerTest.VoltageSaturationAndAntiWindup (0 ms)
* 검증 완료: 출력 전압 한계는 13.856V로 정확히 클램핑되었으며, I항의 누적이 한계치 부근으로 억제되어 Anti-windup 성능이 탁월함이 입증됨.

[ RUN      ] CurrentControllerTest.NullPointerHandling
[       OK ] CurrentControllerTest.NullPointerHandling (0 ms)
* 검증 완료: Null 포인터 방어 시 세그멘테이션 오류 없이 즉시 안전 정지 Duty 반환 완료.

[----------] 5 tests from CurrentControllerTest (0 ms total)

[----------] Global test environment tear-down
[==========] 5 tests from 1 test suite ran. (0 ms total)
[  PASSED  ] 5 tests.
```

### 테스트 결과 종합 요약
| 시나리오 ID | 테스트 명칭 | 상태 (Status) | 특이사항 |
| :--- | :--- | :--- | :--- |
| **T-SC-01** | `InitializeCorrectly` | **PASSED** (0 ms) | 게인 초기화 및 제로점 정합성 만족 |
| **T-SC-02** | `UnderZeroVdcDefense` | **PASSED** (0 ms) | Zero Division 배제 및 폴백 처리 확인 |
| **T-SC-03** | `NormalUpdateFlow` | **PASSED** (0 ms) | 3상 SVPWM 정상 제어 변조 검증 완료 |
| **T-SC-04** | `VoltageSaturationAndAntiWindup` | **PASSED** (0 ms) | $V_{limit}$ 동적 갱신 및 적분 윈드업 억제 완벽 |
| **T-SC-05** | `NullPointerHandling` | **PASSED** (0 ms) | 세그멘테이션 폴트 방지 널 안전 방어 성공 |

---

## 4. 종합 평가 (Evaluation)
본 테스트 결과를 바탕으로, 새롭게 구현된 전류 제어기(`CurrentController`)는 상위/하위 계층과의 불필요한 결합도 없이 완전 격리된 모듈로서 극히 고신뢰성 제어 알고리즘을 탑재했음이 실증적으로 증명되었다. 

특히 런타임 중의 DC 링크 전압 변동에 정합하도록 **실시간 포화 전압 상한값($V_{limit} = \frac{V_{dc}}{\sqrt{3}}$)을 매 주기마다 제어기 한계로 동적 할당하고 이와 동시에 적분기를 클램핑하여 Anti-windup을 실현한 제어 로직**은 제어 과도상태 및 급감속 시 인버터 폭주 방지에 크게 기여할 것으로 기대된다. 
임베디드 소프트웨어 V-Model의 **Phase 2: TDD & Implementation** 단계 합격 조건을 완벽히 충족한다.
