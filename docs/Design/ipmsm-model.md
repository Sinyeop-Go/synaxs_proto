# IPMSM Model Design

## 1. 개요 (Overview)
`plant/motor_presets.hpp`(헤더 전용)의 모터 타입별 `MotorParams` 프리셋과, IPMSM 다형성·릴럭턴스 토크 검증을 명세한다. `PmsmPlant`·물리 모듈은 불변.

## 2. 프리셋 (plant/motor_presets.hpp)
```cpp
namespace plant {
// SPMSM: Ld=Lq (릴럭턴스 토크 0)
inline MotorParams spmsmPreset() {
    MotorParams p;
    p.resistanceOhm=1.0; p.inductanceDhenry=0.01; p.inductanceQhenry=0.01;
    p.fluxWb=0.1; p.inertiaKgM2=0.001; p.frictionNms=0.01; p.polePairs=4;
    return p;
}
// IPMSM: Ld≠Lq (돌극, Lq>Ld)
inline MotorParams ipmsmPreset() {
    MotorParams p = spmsmPreset();
    p.inductanceDhenry=0.008; p.inductanceQhenry=0.012;
    return p;
}
}
```

## 3. 릴럭턴스 토크 (재확인)
```
T = (3/2)P[ λm·i_q + (Ld-Lq)·i_d·i_q ]
   SPMSM(Ld=Lq): 릴럭턴스 항 = 0
   IPMSM(Ld≠Lq): 릴럭턴스 항 ≠ 0  (i_d≠0·i_q≠0 일 때)
```
구현은 pmsm_dq의 `pmsmTorqueNm`에 이미 존재 — IPMSM 프리셋이 이를 활성화.

## 4. 빌드 구조 (CMake)
- `ipmsm_model_test`: `Tests/test_ipmsm_model.cpp + plant/pmsm_plant.cpp + plant/pmsm_dq.cpp + plant/mechanical.cpp + plant/plant_transform.cpp`, 링크 `motor_plant gtest_main`, include `plant/`.

## 5. 단위 테스트 설계 (Test Strategy) — `Tests/test_ipmsm_model.cpp`
* **PresetsSanity**: spmsmPreset Ld==Lq; ipmsmPreset Ld≠Lq, 모든 값 양수.
* **SamePlantCodeRunsIpmsm**: `PmsmPlant` + `ipmsmPreset()` field-aligned 구동 → 가속(ω_m>0). 코드 변경 없이 동작(다형 계약).
* **ReluctanceTorqueActiveForIpmsm**: i_d≠0·i_q≠0 에서 `pmsmTorqueNm(ipmsm)` = 1.5P[λm·iq+(Ld-Lq)id·iq], 릴럭턴스 항 ≠ 0 이며 동일 (λm,P,전류)의 무돌극 값과 다름.
