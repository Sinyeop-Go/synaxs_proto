# NVM (Non-Volatile Memory) Module Requirements

## 1. 개요 (Overview)
본 문서는 DAL(Data Access Layer)의 NVM 모듈과 이를 검증하기 위한 Mock 드라이버 및 단위 테스트에 대한 소프트웨어 요구사항을 정의합니다. NVM 모듈은 상위 어플리케이션 계층이 물리적 메모리(Flash, EEPROM 등)의 종류나 세부 제어 방식에 종속되지 않도록 추상화된 인터페이스를 제공해야 합니다.

## 2. 기능적 요구사항 (Functional Requirements)

### 2.1 하드웨어 추상화 인터페이스 (Hardware Abstraction Interface)
- **REQ-NVM-001**: NVM 모듈은 하드웨어 종속성을 분리하기 위해 함수 포인터 기반의 `NVM_Interface_t` 구조체를 제공해야 한다.
- **REQ-NVM-002**: `NVM_Interface_t`는 다음의 필수 NVM 속성 정보를 포함해야 한다.
  - `total_size`: NVM의 전체 크기 (Bytes)
  - `page_size`: 쓰기 작업의 최소 단위 크기 (Bytes)
  - `sector_size`: 지우기 작업의 최소 단위 크기 (Bytes)
- **REQ-NVM-003**: `NVM_Interface_t`는 다음의 코어 오퍼레이션에 대한 함수 포인터를 포함해야 한다.
  - `read`: 지정된 주소에서 데이터를 읽는 함수
  - `write`: 지정된 주소에 데이터를 쓰는 함수
  - `erase`: 지정된 주소의 섹터를 지우는 함수
  - `is_busy`: 현재 NVM 하드웨어가 작업 중인지 확인하는 함수

### 2.2 공통 동작 (Common Operations)
- **REQ-NVM-004**: DAL 레벨에서 NVM 조작을 위한 공통 API(`NVM_Read`, `NVM_Write`, `NVM_Erase`, `NVM_IsBusy`)를 제공해야 한다.
- **REQ-NVM-005**: 공통 API 호출 시 전달된 `nvm_interface` 내의 함수 포인터가 NULL인 경우 `NVM_REGISTER_FAIL` 에러를 반환해야 한다.

### 2.3 File-based Mock 드라이버 (Mock Driver)
- **REQ-MOCK-001**: 테스트 환경을 위해 PC(Linux 등)에서 동작하는 파일 시스템 기반의 Mock 드라이버를 구현해야 한다.
- **REQ-MOCK-002**: Mock 드라이버는 데이터를 파일(예: `nvm_mock.bin`)에 직접 읽고 씀으로써 NVM의 비휘발성 특성(전원 차단 후 데이터 유지)을 완벽히 모사해야 한다.
- **REQ-MOCK-003**: Mock 드라이버는 여러 단위 테스트 간의 독립성 보장 및 초기 상태 구성을 위해 Mock 파일을 초기화(삭제)할 수 있는 API(예: `Mock_NVM_Reset()`)를 별도로 제공해야 한다.

### 2.4 단위 테스트 (Unit Testing)
- **REQ-TEST-001**: 단위 테스트는 Google Test(GTest) 프레임워크를 기반으로 작성되어야 한다.
- **REQ-TEST-002**: Mock 드라이버를 이용하여 NVM 공통 API(`NVM_Read`, `NVM_Write`, `NVM_Erase`, `NVM_IsBusy`)의 정상 동작을 검증해야 한다.
- **REQ-TEST-003**: 시스템 재시작 시나리오(파일이 유지되는 특성)를 검증하는 테스트 케이스가 포함되어야 한다.
- **REQ-TEST-004**: 유효하지 않은 파라미터 전달 시 에러를 정상적으로 반환하는지 예외 처리 로직을 검증해야 한다.

## 3. 비기능적 요구사항 (Non-Functional Requirements)

- **성능 (Performance)**: Mock 드라이버의 성능 최적화보다는 신뢰성과 실제 비휘발성 동작의 정확한 모사에 중점을 둔다.
- **이식성 (Portability)**: `nvm.h`와 `nvm.c`는 표준 C99 이상을 준수해야 하며, Mock 코드는 표준 C 라이브러리의 파일 입출력 함수를 사용하여 운영체제 간 이식성을 확보해야 한다.
- **격리성 (Isolation)**: 단위 테스트 환경은 상호 간섭이 없어야 하며, 필요시 명시적 Reset 함수 호출을 통해서만 상태를 초기화한다.
