# Requirements Specification: Current Sensor DAL Module

## 1. 개요 (Overview)
본 문서는 서보 드라이브 제어 시스템의 전류 측정을 담당하는 전류 센서 디바이스 추상화 계층(Device Abstraction Layer, DAL)의 요구사항을 정의한다. 하드웨어 비의존적인 설계를 바탕으로 ADC 원시(Raw) 값 취득, 오프셋 교정(Offset Calibration), 전류 변환(Physical Scaling), 저역통과 필터(LPF) 및 과전류 보호(Over-Current Protection, OCP) 기능을 포함한다.

## 2. 기능적 요구사항 (Functional Requirements)

### 2.1 하드웨어 의존성 주입 (Dependency Injection)
- **REQ-FN-HW-01**: 전류 센서 DAL은 특정 MCU나 ADC 주변장치 하드웨어에 종속되지 않아야 한다.
- **REQ-FN-HW-02**: 외부 하드웨어로부터 원시 ADC 값을 읽어올 수 있도록 함수 포인터(`readRaw`)를 사용해 구동 방식을 주입받아야 한다.
- **REQ-FN-HW-03**: 유연한 센서 특성 처리를 위해, Raw ADC에서 물리 전류(Ampere)로 변환하는 함수 포인터(`convertRawToAmps`)를 주입받아 사용할 수 있어야 한다.

### 2.2 물리값 변환 및 스케일링 (Physical Scaling)
- **REQ-FN-SC-01**: 오프셋이 적용된 Raw ADC 데이터와 전류 변환 게인(`gainAmpsPerAdc`)을 활용하여 물리 전류 값(Ampere)으로 변환해야 한다.
- **REQ-FN-SC-02**: 변환 식은 다음과 같아야 한다:
  $$\text{measuredCurrent} = (\text{rawValue} - \text{offsetAdc}) \times \text{gainAmpsPerAdc}$$
- **REQ-FN-SC-03**: 저역통과 필터(LPF)가 활성화(`lpfAlpha` < 1.0)된 경우, 변환된 전류에 다음과 같이 LPF를 적용해야 한다:
  $$\text{actualCurrent} = \text{actualCurrent} + \text{lpfAlpha} \times (\text{measuredCurrent} - \text{actualCurrent})$$

### 2.3 오프셋 교정 (Offset Calibration)
- **REQ-FN-CAL-01**: 서보 기동 전 제로 전류 상태에서 하드웨어 오프셋을 측정하는 오프셋 교정 기능을 지원해야 한다.
- **REQ-FN-CAL-02**: 오프셋 교정 시작(`Current_StartCalibration`), 샘플 누적 및 처리(`Current_UpdateCalibration`) 함수를 제공해야 한다.
- **REQ-FN-CAL-03**: 지정된 샘플 수(`calibrationSampleCount`)만큼 ADC Raw 값을 누적하여 평균값을 구하고, 이를 `offsetAdc`에 반영해야 한다. 
- **REQ-FN-CAL-04**: 오프셋 교정 시작 시 샘플 수를 동적으로 지정하되, 지정된 값이 0인 경우 기본 매크로 상수(`CURRENT_CALIBRATION_SAMPLES_DEFAULT = 256`)를 적용해야 한다.
- **REQ-FN-CAL-05**: 오프셋 교정 중에는 상태가 `CURRENT_RESULT_CALIBRATING`이어야 하며, 완료 후에는 `isCalibrated` 플래그를 true로 설정하고 상태를 `CURRENT_RESULT_OK`로 전이해야 한다.
- **REQ-FN-CAL-06**: 교정 도중 ADC 하드웨어 읽기 오류 발생 시 즉시 교정을 중단하고 `CURRENT_RESULT_HW_ERR` 상태로 전이해야 한다.
- **REQ-FN-CAL-07**: 교정되지 않은 상태에서 `Current_Update`를 호출할 경우 상태는 `CURRENT_RESULT_NOT_CALIBRATED`를 반환하며 구동을 차단해야 한다.

### 2.4 안전 및 과전류 보호 (Safety & Over-Current Protection)
- **REQ-FN-SF-01**: 하드웨어 보호를 위해 과전류 보호(Over-Current Protection, OCP) 기능을 탑재해야 한다.
- **REQ-FN-SF-02**: 측정된 실제 전류의 절댓값(`fabsf(actualCurrent)`)이 시스템 한계값인 `limitMaxCurrent`를 초과할 경우 바로 트립을 걸지 않고, OCP 지연 틱 카운터(`cntOcpTicks`)를 증가시킨다.
- **REQ-FN-SF-03**: 카운터가 지정된 한계 틱 수(`limitOcpDelayTicks`)에 도달했을 때 최종적으로 `CURRENT_RESULT_OCP` 에러 상태를 트리거해야 한다 (Glitch Filter).
- **REQ-FN-SF-04**: 전류가 안전 범위로 복귀했을 때의 거동은 설정 인자(`isOcpLatch`)에 의해 결정되어야 한다.
  - `isOcpLatch == true` (엄격한 래치 모드): 에러 상태가 지속적으로 고정(Latch)되며, 명시적인 리셋 명령(`Current_ResetState`)이 호출되기 전까지 복구되지 않는다.
  - `isOcpLatch == false` (자동 복구 모드): 전류가 안전 범위 내로 복귀하면 즉시 `CURRENT_RESULT_OK`로 자동 해제된다.

## 3. 비기능적 요구사항 (Non-Functional Requirements)

### 3.1 코딩 규칙 및 네이밍 컨벤션
- **REQ-NF-CD-01**: 모든 함수 및 구조체 필드는 `camelCase`를 준수해야 한다.
- **REQ-NF-CD-02**: 상수 및 매크로는 `UPPER_SNAKE_CASE`를 준수해야 한다.
- **REQ-NF-CD-03**: 구조체 및 열거형 타입은 `PascalCase`를 준수해야 한다.
- **REQ-NF-CD-04**: 4칸의 공백(4 spaces) 인덴트를 준수해야 한다.
- **REQ-NF-CD-05**: 헤더 파일은 지정된 Header Guard 및 주석 포맷을 준수해야 한다.

### 3.2 신뢰성 및 테스트 가능성 (Testability)
- **REQ-NF-TE-01**: 테스트 환경에서 실제 ADC 하드웨어 없이 모듈을 검증할 수 있도록 Mock 드라이버(`mock_current`)를 제공해야 한다.
- **REQ-NF-TE-02**: Google Test 프레임워크를 사용하여 100%에 가까운 테스트 커버리지를 확보해야 한다.
- **REQ-NF-TE-03**: 비정상적인 널 포인터 및 오동작 파라미터 유입에 대비한 예외 처리가 완벽해야 한다.
