# VDC (Voltage DC) Module DAL Requirements

## 1. 개요 (Overview)
본 문서는 VDC(DC Link 전압) 모듈의 Driver Abstraction Layer (DAL) 구현 및 단위 테스트를 위한 하드웨어 Mock 모듈 개발의 요구사항을 정의한다.
실제 하드웨어 없이 PC 환경에서 DC Link 전압 측정, 스케일링, 디지털 필터링, 그리고 OVP(과전압)/UVP(저전압)/Timeout 등의 보호 및 에러 검출 로직을 완벽하게 검증하는 것을 목표로 한다.

## 2. 기능 요구사항 (Functional Requirements)

### 2.1 인터페이스 규격 준수
- `vdc.h`에 정의된 `vdc_t` 구조체의 함수 포인터 인터페이스를 엄격히 준수한다.
  - `read`: 스케일링 및 필터링이 적용된 최종 전압값(V)을 반환한다.
  - `get_error`: 발생한 에러(OVP, UVP, TIMEOUT 등)를 비트마스크 형태로 반환한다.
  - `get_state`: 현재 상태(정상, 폴트 등)를 반환한다.
  - `update`: 주기적으로 호출되어 ADC Raw 값을 기반으로 전압 스케일링, 필터링 연산 및 에러 검출 로직을 갱신한다.
  - `notify_timeout`: 통신이나 ADC 업데이트 지연 시 타임아웃 에러를 발생시킨다.

### 2.2 설정값 동적 주입 (Configuration Injection)
- 스케일링 계수(Gain, Offset), 필터링 설정(Cut-off frequency, 이동 평균 버퍼 등), OVP/UVP 임계값(Threshold) 등 하드웨어 종속적인 설정값은 `vdc_t` 구조체의 `prv_data` 포인터를 통해 동적으로 주입받아 초기화되어야 한다 (옵션 A 채택).
- 이를 위해 `vdc_config_t` 형태의 설정 구조체를 명세한다.

### 2.3 에러 처리 및 보호 로직 (Error Handling & Protection)
- **OVP (Over-Voltage Protection)**: 측정된 전압이 설정된 OVP 임계값을 초과할 경우 `VDC_ERR_OVP`를 발생시키고 상태를 Fault로 변경한다.
- **UVP (Under-Voltage Protection)**: 측정된 전압이 설정된 UVP 임계값 미만일 경우 `VDC_ERR_UVP`를 발생시키고 상태를 Fault로 변경한다.
- **Timeout**: `notify_timeout` 함수가 호출되면 `VDC_ERR_TIMEOUT`을 발생시키고 상태를 Fault로 변경한다.

### 2.4 단위 테스트용 하드웨어 Mock (Hardware Mock for Unit Testing)
- `mocks/mock_vdc.h` 및 `mocks/mock_vdc.c` 구현.
- `DRIVER_REGISTER` 매크로와 `fp_register_vdc` 함수 포인터를 사용하여 Mock을 시스템에 주입할 수 있어야 한다.
- Mock 모듈을 통해 임의의 ADC Raw 전압을 주입하여 정상 동작, OVP, UVP 발생 등의 시나리오를 단위 테스트 환경에서 구동 가능하게 한다.

## 3. 비기능 요구사항 (Non-Functional Requirements)

### 3.1 독립성 및 재사용성
- VDC 제어 로직은 특정 MCU나 하드웨어 아키텍처에 종속되지 않는 순수 C (C99 표준) 로직으로 작성되어야 한다.
- 테스트 환경은 Google Test 프레임워크를 기반으로 하며 전원 사이클(초기화/파괴)에 독립적으로 동작해야 한다.

### 3.2 테스트 커버리지
- VDC 모듈의 핵심 기능(스케일링, 필터링 동작 유효성, OVP/UVP 경계 조건 등)에 대한 Google Test 기반 유닛 테스트를 구현하여 정상 및 예외 동작을 입증해야 한다.
