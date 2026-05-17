# NVM Mock 구현 및 단위 테스트 완료 결과

작성한 설계안 및 구현 계획에 따라 NVM 하드웨어를 모사하는 File-based Mock 모듈과 검증용 Google Test 작성을 모두 완료했습니다.

## 구현 사항 요약 (Changes Made)

1. **`mocks/mock_nvm.h`, `mocks/mock_nvm.c` 구현**
   - **File-based I/O**: `fopen`, `fread`, `fwrite` 등 C 표준 파일 시스템 기반으로 비휘발성 특성 모사.
   - **등록 시스템 적용**: `register_nvm_mock` 함수와 `DAL/drivers.h`의 매크로를 연동하여 `NVM_Interface_t` 내부를 사용자 모르게 캡슐화된 상태로 초기화.
   - **안전한 초기화 및 삭제**: `Mock_NVM_Reset`을 통해 언제든 기존 상태를 파괴하고 깔끔하게 새로 시작할 수 있는 환경 제공.

2. **`Tests/test_nvm.cpp` 구현**
   - Google Test의 Test Fixture (`SetUp`, `TearDown`) 구조를 적용하여 테스트 전후 완벽한 독립성 보장.
   - C++ 테스트 파일 내에서 C 헤더 인식 시 발생한 맹글링(Mangling) 오류 방지를 위해 `extern "C"` 래핑 적용.

3. **`CMakeLists.txt` 파일 수정**
   - `HAL/` 디렉토리를 `DAL/`로 수정하고 새로 작성한 Mock 파일들의 경로 매핑 반영.
   - 단위 테스트 실행을 위한 Google Test 의존성 연동 재확인.

## 테스트 수행 결과 (Validation Results)

전체 7개의 테스트 항목이 성공적으로 패스되었습니다!

*   `IsBusyReturnsFalse` - `is_busy` 상태 확인 (항상 false 정상)
*   `WriteAndReadSingleByte` - 1바이트 쓰기 및 읽기 확인
*   `WriteAndReadMultipleBytes` - 여러 바이트 데이터 쓰기 및 정확한 값 리턴 확인
*   `EraseSector` - 영역 지우기 후 `0xFF` 초기화 여부 확인
*   `ErrorHandlingOutOfBounds` - `total_size` 밖의 주소에 접근 시 반환되는 에러 코드 검증
*   `ErrorHandlingAlignment` - 섹터 크기에 정렬되지 않은 `size`와 `address` 파라미터 전달 시 에러 검증
*   `PersistenceTest` (상태 유지) - Mock 객체 언마운트 후 재연결 시 데이터가 사라지지 않고 읽히는지 검증

모든 구현 내용과 테스트 결과는 이 파일과 `task.md`를 통해 확인하실 수 있습니다. 추가적인 수정이나 도움이 필요한 부분이 있으시면 편하게 말씀해 주세요!
