# NVM Mock 및 단위 테스트 설계안 (Design Document)

## 1. 아키텍처 및 컴포넌트 구조

*   **컴포넌트 구성**:
    *   `mocks/mock_nvm.h` & `.c`: NVM 하드웨어의 동작을 파일 시스템(C Standard I/O)으로 흉내 내는 Mock 전용 모듈입니다. DAL 계층과 완벽히 호환되는 `NVM_Interface_t`를 생성합니다.
    *   `tests/test_nvm.cpp`: Google Test 프레임워크를 기반으로 작성된 NVM 모듈 통합 및 단위 테스트 코드입니다.

## 2. API 설계 및 초기화 방식 (Registration)

*   **Mock 드라이버 등록 및 연결**:
    *   `void register_nvm_mock(NVM_Interface_t* nvm_interface)`: 빈 `NVM_Interface_t` 구조체를 전달받아, 내부의 함수 포인터(`read`, `write`, `erase`, `is_busy`) 및 스펙(크기 등)을 Mock 구현 함수로 채워줍니다.
    *   `void unregister_nvm_mock(NVM_Interface_t* nvm_interface)`: 연결을 해제하고 초기 상태로 되돌립니다.
    *   **사용성 (Abstraction)**: 상위 계층(또는 테스트 코드)에서는 `DAL/drivers.h`의 매크로를 사용하여 `DRIVER_REGISTER(nvm, nvm_mock);`을 호출합니다. 이후 `fp_register_nvm(&my_nvm_if)`을 호출하면 내부 하드웨어 인스턴스(`instance`)를 몰라도 인터페이스가 완벽하게 연결됩니다.
*   **Mock 파일 제어 API (테스트 환경 전용)**:
    *   `void Mock_NVM_SetFilePath(const char* filepath)`: (선택적) 기본 파일명(`nvm_mock.bin`) 외에 파일 경로를 변경해야 할 때 사용합니다.
    *   `void Mock_NVM_Reset(void)`: 현재 파일 핸들을 닫고, 디스크에서 해당 파일을 물리적으로 삭제(`remove()`)하여 완전히 깨끗한 플래시 상태로 되돌립니다.
*   **자료 구조 보호**:
    *   파일 핸들(`FILE*`) 정보는 `.c` 파일 내부에 정적(static) 구조체로 캡슐화하여, 외부에서는 절대 파일 핸들의 존재를 알지 못하도록 보호합니다.

## 3. 데이터 흐름 및 파일 I/O (Data Flow)

*   **초기화 (Init)**: 파일 오픈 시 파일 크기를 측정하여, 지정된 `Total Size`보다 작을 경우 `0xFF`로 전체를 채워 가상의 플래시 메모리 초기 상태를 모사합니다.
*   **읽기/쓰기 (Read/Write)**: `fseek`을 이용하여 해당 `address`로 오프셋을 이동시킨 뒤, `fread` / `fwrite`를 통해 파일 데이터를 직접 제어합니다.
*   **지우기 (Erase)**: 지정된 `address`로 이동한 뒤, NVM의 지우기 특성을 모사하기 위해 `size` 크기만큼 `0xFF`를 채워 덮어씁니다.
*   **동작 중 확인 (Is Busy)**: 파일 I/O는 동기적으로 처리되므로 항상 `false`를 반환합니다.

## 4. 예외 처리 및 에러 핸들링 (Error Handling & Edge Cases)

*   **메모리 범위 초과 (Out of Bounds)**: `address + size > total_size` 인 경우 `NVM_RESULT_INVALID_PARAM`을 반환하고 파일 I/O를 수행하지 않습니다.
*   **정렬 에러 (Alignment)**: 플래시 쓰기/지우기는 스펙상 Page/Sector 크기 단위로 이루어지므로, `address` 또는 `size`가 이에 정렬되지 않은 경우 `NVM_RESULT_ALIGNMENT_ERR`를 반환할 수 있도록 예외 로직을 둡니다.

## 5. 테스트 전략 (Testing Strategy)

Google Test 프레임워크의 Fixture (`Test` 클래스의 `SetUp`, `TearDown`)를 적극 활용합니다.

1.  **기본 기능 검증 (Positive Tests)**: Write 후 Read를 수행하여 값이 일치하는지 확인. Erase 수행 후 Read 시 모든 데이터가 `0xFF` 인지 확인.
2.  **비휘발성 검증 (Persistence Test)**: 데이터를 Write한 후 Mock 시스템을 강제로 닫고(Close), 다시 `Init`했을 때 이전 데이터가 그대로 유지되어 있는지 확인.
3.  **독립성 보장 (Isolation Test)**: 개별 단위 테스트가 시작될 때는 `Mock_NVM_Reset()`을 활용하여 항상 빈 플래시 상태에서 시작하도록 구성.
4.  **예외 검증 (Negative Tests)**: 잘못된 주소 쓰기, 범위를 벗어난 크기의 읽기 등을 시도하여 올바른 에러 코드(`NVM_RESULT_INVALID_PARAM` 등)를 뱉는지 검증.
