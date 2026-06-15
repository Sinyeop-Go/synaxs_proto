# 설계: IMotorPlant 인터페이스 (feat-imotorplant-iface)

> 요구사항: `docs/Requirements/imotorplant.md`

## 1. 파일/타깃 구성

```
plant/imotorplant.hpp          인터페이스 + 값 타입 (헤더 전용, namespace plant)
Tests/test_imotorplant.cpp     계약 테스트 (가짜 plant)

CMake:
  motor_plant         (INTERFACE 라이브러리 — 헤더 경로 제공, 항상 존재)
  imotorplant_test    (실행파일 — motor_plant + gtest_main 링크)
  motor_plant_models  (STATIC — 구체 모델 .cpp 생기면 활성화, feat-spmsm-model)
```

헤더 전용 인터페이스이므로 `motor_plant`는 CMake **INTERFACE** 라이브러리. 구체 모델이 생기면 `motor_plant_models`(STATIC)가 `motor_plant`를 링크한다.

## 2. 타입 설계 (namespace `plant`, double, camelCase+단위접미사)

```cpp
struct MotorParams {
    double   resistanceOhm;     // 상저항 R [Ω]
    double   inductanceDhenry;  // d축 인덕턴스 Ld [H]
    double   inductanceQhenry;  // q축 인덕턴스 Lq [H] (SPMSM: =Ld)
    double   fluxWb;            // 영구자석 자속 λm [Wb]
    double   inertiaKgM2;       // 회전자 관성 J [kg·m²]
    double   frictionNms;       // 점성 마찰 B [N·m·s]
    unsigned polePairs;         // 극쌍수 P [-]
    double   gearRatio;         // 기어비 [-]
};
struct PlantInput  { double phaseVoltageU/V/Wvolt; double dcLinkVoltageVolt; };
struct PlantOutput { double mechAngleRad, mechVelocityRadSec;
                     double phaseCurrentU/V/Wamp; double torqueNm; };
```
- 모든 멤버는 기본 멤버 초기화(`= 0.0`, `polePairs = 1`, `gearRatio = 1.0`)로 안전 기본값.

## 3. 인터페이스

```cpp
class IMotorPlant {
public:
    virtual ~IMotorPlant() = default;
    virtual void        reset(const MotorParams& params) = 0;
    virtual PlantOutput step(const PlantInput& input, double dtSec) = 0;
    virtual void        setLoadTorque(double loadTorqueNm) = 0;
};
```
- 전기각은 출력에 포함하지 않는다 — 드라이브가 θ_e = P·θ_m 으로 유도(경계 최소화).
- `step`은 plant 내부에서 UVW→dq 변환을 숨기고 UVW로만 입출력(구체 모델 책임).

## 4. 테스트 설계 (계약 검증)

`Tests/test_imotorplant.cpp`에 물리 없이 호출 가능성만 보는 최소 `FakePlant`(IMotorPlant 구현)로:
- **DefaultsAreZeroed**: 값 타입 기본값(0, polePairs=1, gearRatio=1) 확인.
- **PolymorphicUsageThroughBasePointer**: `IMotorPlant*`로 reset→step 호출, 양의 입력→가속(다형성 계약).
- **ResetClearsState**: step 후 reset → 상태 0 복귀.
- **SetLoadTorqueOpposesMotion**: 부하 토크가 구동 토크를 상쇄.

> RED: 헤더 부재 시 컴파일 실패 → GREEN: 헤더 작성 후 통과. 구체 물리 검증은 `feat-spmsm-model`에서.

## 5. 위험 & 완화
| 위험 | 완화 |
|------|------|
| 인터페이스가 IPMSM/AFPM/BLDC를 못 담음 | UVW 입출력 + dq 파라미터(Ld≠Lq 포함)로 4모델 포괄 설계(plan §1 체크포인트). |
| C++ 표준(C++14)에서 중첩 namespace 미지원 | 단일 `namespace plant` 사용(C++14 안전). ROS2 합류 시 C++17 승급 검토. |
