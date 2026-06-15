# AFPM Model Design

## 1. 개요 (Overview)
`plant/motor_presets.hpp`에 `afpmPreset()`를 추가하고, AFPM이 `PmsmPlant` 코드 변경 없이 동작함을 검증한다. 물리 모듈·인터페이스 불변.

## 2. 프리셋 (plant/motor_presets.hpp 추가)
```cpp
// AFPM: 축방향 자속. dq 모델 동일, 파라미터만 차이(통상 극쌍수↑, 인덕턴스↓).
inline MotorParams afpmPreset() {
    MotorParams p;
    p.resistanceOhm=0.5; p.inductanceDhenry=0.005; p.inductanceQhenry=0.005;
    p.fluxWb=0.15; p.inertiaKgM2=0.002; p.frictionNms=0.015; p.polePairs=8;
    return p;
}
```

## 3. 빌드 구조 (CMake)
- `afpm_model_test`: `Tests/test_afpm_model.cpp + plant/pmsm_plant.cpp + plant/pmsm_dq.cpp + plant/mechanical.cpp + plant/plant_transform.cpp`, 링크 `motor_plant gtest_main`, include `plant/`.

## 4. 단위 테스트 설계 (Test Strategy) — `Tests/test_afpm_model.cpp`
* **AfpmPresetSanity**: afpmPreset 값 양수, polePairs≥1, SPMSM 프리셋과 구별(파라미터 다름).
* **SamePlantCodeRunsAfpm**: `PmsmPlant` + `afpmPreset()` field-aligned 구동 → 가속(ω_m>0). 코드/인터페이스 무변경(다형 계약).
