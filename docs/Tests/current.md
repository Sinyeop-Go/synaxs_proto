# Test Report: Current Sensor DAL Module

## 1. 테스트 개요
* **모듈명**: Current Sensor DAL (Device Abstraction Layer)
* **테스트 프레임워크**: Google Test (GTest) & Google Mock (GMock)
* **테스트 목적**: 하드웨어 의존성이 배제된 전류 센서 DAL 드라이버의 물리값 스케일링, 동적 오프셋 캘리브레이션, LPF 필터링, Glitch Filter 기반 OCP 래치/자가복구 모드 및 비정상 조건에서의 예외 가드 로직을 엄격하게 검증한다.
* **테스트 일시**: 2026-05-19
* **테스트 수행 환경**: Ubuntu (Linux), CMake 빌드 시스템

---

## 2. 테스트 환경 및 설정
* **구현 파일**:
  * [current.h](file:///home/sygo/workspace/sinaxis-proto/DAL/current/current.h)
  * [current.c](file:///home/sygo/workspace/sinaxis-proto/DAL/current/current.c)
* **Mock 및 테스트 파일**:
  * [mock_current.h](file:///home/sygo/workspace/sinaxis-proto/mocks/mock_current.h)
  * [mock_current.c](file:///home/sygo/workspace/sinaxis-proto/mocks/mock_current.c)
  * [test_current.cpp](file:///home/sygo/workspace/sinaxis-proto/Tests/test_current.cpp)

---

## 3. 테스트 시나리오 및 수행 결과

모든 테스트 시나리오는 빌드 에러 없이 성공적으로 수행되었으며, **8개 테스트 케이스 전체가 100% 통과(PASSED)**하였습니다.

| 번호 | 테스트 케이스명 (Test Case) | 검증 목적 | 결과 |
| :--- | :--- | :--- | :---: |
| 1 | `OffsetCalibration_DynamicSamplesAndDefault` | 동적 오프셋 교정 시 샘플 수 지정(기본값 256회 포함) 및 평균 계산 무결성 검증 | **PASS** |
| 2 | `OffsetCalibration_HwErrorHandling` | 교정 도중 ADC 하드웨어 읽기 에러 발생 시 상태 전이 및 안전 강제 중단 검증 | **PASS** |
| 3 | `ScalingAndLpfFiltering` | ADC 원시값의 전류 물리 변환 식 및 LPF 필터링 1차 지연 응답 수렴 검증 | **PASS** |
| 4 | `OcpGlitchFilterAndLatchMode` | 절댓값 기준 최대치 초과 시 연속 지연 Ticks 검증 및 래치(Latch) 상태 잠금 유지 검증 | **PASS** |
| 5 | `OcpAutoRecoveryMode` | OCP 자가 복구(`isOcpLatch == false`) 모드에서 전류 정상 복귀 시 자동 안전 복구 기능 검증 | **PASS** |
| 6 | `OcpNegativeValueDetection` | 음수 방향의 역전류 과전류(OCP) 발생 시 절댓값 감지 및 필터링 동작성 검증 | **PASS** |
| 7 | `UncalibratedSafetyBlock` | 센서 캘리브레이션이 완료되지 않은 경우 전류 계측 및 갱신 전면 차단 검증 | **PASS** |
| 8 | `NullPointerSafetyGuards` | 구조체 또는 함수 포인터가 `NULL`로 주입되었을 때 하드웨어 예외(Crash) 예방 상태 검증 | **PASS** |

---

## 4. 테스트 세부 수행 로그 (Terminal Output)

```bash
Running main() from /home/sygo/workspace/sinaxis-proto/build/_deps/googletest-src/googletest/src/gtest_main.cc
[==========] Running 8 tests from 1 test suite.
[----------] Global test environment set-up.
[----------] 8 tests from CurrentTest
[ RUN      ] CurrentTest.OffsetCalibration_DynamicSamplesAndDefault
[       OK ] CurrentTest.OffsetCalibration_DynamicSamplesAndDefault (0 ms)
[ RUN      ] CurrentTest.OffsetCalibration_HwErrorHandling
[       OK ] CurrentTest.OffsetCalibration_HwErrorHandling (0 ms)
[ RUN      ] CurrentTest.ScalingAndLpfFiltering
[       OK ] CurrentTest.ScalingAndLpfFiltering (0 ms)
[ RUN      ] CurrentTest.OcpGlitchFilterAndLatchMode
[       OK ] CurrentTest.OcpGlitchFilterAndLatchMode (0 ms)
[ RUN      ] CurrentTest.OcpAutoRecoveryMode
[       OK ] CurrentTest.OcpAutoRecoveryMode (0 ms)
[ RUN      ] CurrentTest.OcpNegativeValueDetection
[       OK ] CurrentTest.OcpNegativeValueDetection (0 ms)
[ RUN      ] CurrentTest.UncalibratedSafetyBlock
[       OK ] CurrentTest.UncalibratedSafetyBlock (0 ms)
[ RUN      ] CurrentTest.NullPointerSafetyGuards
[       OK ] CurrentTest.NullPointerSafetyGuards (0 ms)
[----------] 8 tests from CurrentTest (0 ms total)

[----------] Global test environment tear-down
[==========] 8 tests from 1 test suite ran. (0 ms total)
[  PASSED  ] 8 tests.
```

---

## 5. 결론 및 향후 조치 권장
1. **신뢰성 검증 완료**: 이중 안전 잠금(Calibration 미완료 시 차단, Null pointer 방어)과 Glitch Filter를 포함한 과전류 보호 모드가 완벽히 검증되었습니다.
2. **Servo Control Integration 준비**: 다음 단계에서는 이번 모듈을 모터 서보 제어기(`ServoController`) 및 인버터 구동 스테이지와 결합하여 전류 피드백 루프 및 안전 비상 정지(E-Stop) 연동을 진행할 것을 강력히 권장합니다.
