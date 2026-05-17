# Sinaxis-Proto (Embedded & Servo Control Abstraction Prototype)

본 프로젝트는 고신뢰성 임베디드 및 서보 제어 시스템을 위해 하드웨어 독립적인 아키텍처를 정의하고, 기능 안전과 모듈화를 극대화한 HAL/DAL(Hardware/Device Abstraction Layer) 아키텍처의 C/C++ 기반 프로토타입입니다.

실제 타겟 하드웨어(MCU, 레지스터 등) 없이도 PC 환경에서 모든 제어 기능과 비선형 신호 변환, 안전 차단 로직 등을 완벽하게 시뮬레이션하고 테스트할 수 있도록 **TDD(Test-Driven Development)** 개발 프레임워크와 메모리 기반의 **Mock 기술**을 적용하였습니다.

---

## 1. 프로젝트 주요 특징 (Key Features)

- **완벽한 하드웨어 독립성 (Hardware-Agnostic Design)**
  - 함수 포인터 기반의 인터페이스 모델을 통해 상위 제어 로직과 하위 하드웨어 종속적인 입출력(ADC, Flash, I/O 등) 드라이버를 완벽히 격리시켰습니다.
- **TDD (Test-Driven Development) & CI/CD 검증**
  - 모든 기능은 테스트가 선행적으로 정의(Red)된 후 최소 기능 구현(Green)과 지속적인 리팩토링(Refactor)의 철칙을 지켜 개발되었습니다.
  - Google Test 프레임워크를 기반으로 빌드 및 전체 테스트의 성공을 로컬 빌드와 가상 환경에서 검증합니다.
- **확장 가능한 비선형 신호 처리 아키텍처**
  - 모듈별 LPF(Low-Pass Filter) 및 복잡한 센서 특성(NTC 서미스터의 LUT/방정식 기반 비선형 보정 기능)을 인터페이스 레이어에 함수 포인터 및 Context를 주입(Injection)받는 유연한 형태로 설계하였습니다.

---

## 2. 시스템 아키텍처 및 디렉터리 구조

```
sinaxis-proto/
├── DAL/                   # Device Abstraction Layer (장치 추상화 계층)
│   ├── nvm/               # 비휘발성 메모리 (Flash/EEPROM 등) 공통 인터페이스
│   ├── vdc/               # DC Link 전압 신호 입력 및 OVP/UVP 보호 모듈
│   ├── temp/              # 온도 입력 및 비선형 센서 스케일러, OTP/UTP 보호 모듈
│   └── drivers.h          # 공통 드라이버 등록 인터페이스
├── mocks/                 # 단위 테스트용 하드웨어 시뮬레이터 (Mock 드라이버)
│   ├── mock_nvm.c/.h      
│   ├── mock_vdc.c/.h      
│   └── mock_temp.c/.h     
├── Tests/                 # Google Test 프레임워크 기반의 유닛 테스트 코드
│   ├── test_nvm.cpp
│   ├── test_vdc.cpp
│   └── test_temp.cpp
├── docs/                  # 아키텍처 및 설계 요구사항 문서화 자산
│   ├── Requirements/      # nvm.md, vdc.md, temp.md의 모듈별 기능 사양 정의
│   ├── Design/            # Sequence Diagram 및 클래스 인터페이스 설계 명세
│   └── Tests/             # 단위 테스트 결과 및 정상/예외 동작 분석 보고서
├── utils/                 # CRC 및 수학 유틸리티 패키지
└── CMakeLists.txt         # 크로스플랫폼 타겟 빌드 및 테스트 자동화 스크립트
```

---

## 3. 핵심 아키텍처 모듈 설명

### 3.1 Non-Volatile Memory (NVM) DAL
- **주요 기능**: 플래시/EEPROM 쓰기 시 CRC 체크섬(CRC-16/32)을 자동 생성 및 추가 보존하고, 읽기 시 이를 자체 검증하는 데이터 무결성 추상화 레이어.
- **예외 안전**: 페이지 및 섹터 바운더리 검출, 기기 상태 바쁜 동안(Busy)의 보호 제어 지원.

### 3.2 DC Link Voltage (VDC) DAL
- **주요 기능**: DC Link 전압 ADC 입력을 취득하여 선형 변환 게인/오프셋 스케일링을 거쳐 LPF 필터링 처리.
- **안전 제어**: 전압의 과전압 보호(OVP), 저전압 보호(UVP) 한계 초과 시 즉각적인 고장(Fault) 상태 검출 및 보호 상태 전이 처리.

### 3.3 Temperature (TEMP) DAL
- **주요 기능**: 모터 온도, IPM 온도를 취득하는 모듈로 NTC 등의 고도 비선형 곡선을 유연하게 변환할 수 있도록 함수 포인터 주입 설계 적용.
- **안전 제어**: 과온 보호(OTP) 및 저온 보호(UTP) 상태 판정 및 예외적인 센서 하드웨어 단선/고장 상태 자동 검출.

---

## 4. 빌드 및 테스트 방법 (How to Build & Run Tests)

본 프로젝트는 크로스플랫폼 CMake를 지원하므로 터미널 환경에서 간편하게 빌드 및 테스트를 구동할 수 있습니다.

### 4.1 사전 준비 사항
- **CMake**: 버전 3.14 이상
- **C/C++ 컴파일러**: GCC, Clang, MSVC 등 지원
- **Make** 또는 ninja 빌드 툴

### 4.2 빌드 및 테스트 실행 단계
```bash
# 1. 빌드 디렉터리 생성 및 진입
mkdir -p build
cd build

# 2. CMake 구성 생성 (Google Test 자동 획득 및 설정 포함)
cmake ..

# 3. 프로젝트 빌드 실행
make

# 4. 전체 단위 테스트(CTest) 실행 및 결과 시각화
ctest -V
```

---

## 5. 코딩 컨벤션 및 안전 지침

- **변수 및 함수 명명법**: `camelCase` 표기 방식을 적용하여 직관적 식별이 가능합니다 (`actualTemperature`, `Temp_Update`).
- **구조체 및 열거형**: `PascalCase` 명명 및 접미사(`_t`)를 표기합니다.
- **상수 및 매크로**: `UPPER_SNAKE_CASE` 표기 방식을 사용합니다 (`TEMP_RESULT_OK`).
- **안전 제일 방어 코드**: 모든 제어 함수 도입부에 필수 파라미터 및 하위 드라이버 포인터의 `NULL` 검사를 최우선으로 진행하여 런타임 NullPointer 역참조를 예방합니다.
