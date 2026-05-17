# Temperature (temp) DAL Requirements

## 1. 개요 (Overview)
본 문서는 모터 온도, IPM 온도 등 임베디드 시스템 내의 온도 측정값을 관리하는 Temperature 모듈의 Driver Abstraction Layer (DAL) 구현 및 단위 테스트를 위한 하드웨어 Mock 모듈 개발의 요구사항을 정의한다.
실제 하드웨어 없이 PC 환경에서 온도 측정, 룩업 테이블(LUT) 및 수식 기반의 비선형 변환, 디지털 필터링, 그리고 OTP(과온 보호) / UTP(저온 보호) 등의 보호 및 에러 검출 로직을 완벽하게 검증하는 것을 목표로 한다.

## 2. 기능 요구사항 (Functional Requirements)

### 2.1 인터페이스 규격 준수
- `temp.h`에 정의된 `TempInterface_t` 구조체의 인터페이스를 엄격히 준수한다.
  - `readRaw`: ADC 등 하드웨어 장치로부터 Raw 값을 읽어온다.
  - `convertRawToTemp`: Raw 값을 물리적 온도(Celsius)로 변환하는 함수 포인터. NTC 서미스터 등을 위한 LUT 및 방정식 기반 변환을 주입(Injection)받아 유연하게 처리한다.
  - `Temp_Update`: 주기적으로 호출되어 Raw 읽기, 변환, 필터링(LPF) 연산 및 보호 로직 검출 상태를 갱신한다.
  - `Temp_GetTemperature`: 필터링이 완료된 최종 온도값을 반환한다.
  - `Temp_GetState`: 현재 상태(정상, 폴트 등)를 반환한다.

### 2.2 설정값 및 변환 알고리즘 동적 주입 (Configuration & Algorithm Injection)
- LPF 필터 계수(`lpfAlpha`), OTP/UTP 임계값 등의 설정과 비선형 변환 로직(LUT 데이터, 수식의 상수 등)은 하드웨어 종속적일 수 있으므로 외부에서 주입받아 초기화되어야 한다.
- 변환 함수(`convertRawToTemp`)에서 사용할 컨텍스트 데이터는 `pConversionContext` 포인터를 통해 전달하여 하위 구현의 유연성을 보장한다.

### 2.3 에러 처리 및 보호 로직 (Error Handling & Protection)
- **OTP (Over-Temperature Protection)**: 측정된 온도가 설정된 OTP 임계값을 초과할 경우 `TEMP_RESULT_OTP`를 발생시키고 상태를 Fault로 변경한다.
- **UTP (Under-Temperature Protection)**: 측정된 온도가 설정된 UTP 임계값 미만일 경우 `TEMP_RESULT_UTP`를 발생시키고 상태를 Fault로 변경한다.
- **HW Error**: `readRaw` 실패나 Null 포인터 등 파라미터 에러 발생 시 `TEMP_RESULT_HW_ERR` 또는 `TEMP_RESULT_INVALID_PARAM`을 반환하고 보호 상태로 진입한다.

### 2.4 단위 테스트용 하드웨어 Mock (Hardware Mock for Unit Testing)
- `mocks/mock_temp.h` 및 `mocks/mock_temp.c` 구현.
- `register_temp_mock` 등의 매핑용 함수 포인터를 사용하여 Mock을 시스템에 주입할 수 있어야 한다.
- Mock 모듈을 통해 임의의 ADC Raw 값 또는 하드웨어 에러 상태를 주입하여 정상 동작, OTP, UTP 발생, 사용자 정의 변환 함수 작동 여부를 단위 테스트 환경에서 구동 가능하게 한다.

## 3. 비기능 요구사항 (Non-Functional Requirements)

### 3.1 독립성 및 재사용성
- Temperature DAL 로직은 특정 MCU나 하드웨어 아키텍처에 종속되지 않는 순수 C (C99 표준) 로직으로 작성되어야 한다.
- 변환 함수 포인터를 활용함으로써 선형 센서와 비선형 센서(NTC 등)를 동일한 모듈 내에서 설정만 달리하여 재사용할 수 있어야 한다.

### 3.2 테스트 커버리지
- Temperature 모듈의 핵심 기능(비선형 스케일링 호출, 필터링 동작 유효성, OTP/UTP 경계 조건, 예외 처리 등)에 대한 Google Test 기반 유닛 테스트를 구현하여 정상 및 예외 동작을 철저히 입증해야 한다.
