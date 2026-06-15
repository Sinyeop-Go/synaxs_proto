# Plant Transform Design

## 1. 개요 (Overview)
`plant/plant_transform.{hpp,cpp}`(namespace plant, double)의 좌표변환 4종 구조와 수식을 명세한다. 드라이브 코어 `Control/foc`(float)와 동일한 amplitude-invariant 컨벤션을 따른다.

## 2. 데이터 구조 (Data Structures)
```cpp
namespace plant {
struct Uvw       { double u = 0.0, v = 0.0, w = 0.0; };  // 3상 (U,V,W) — 전압[V] 또는 전류[A]
struct AlphaBeta { double alpha = 0.0, beta = 0.0; };    // 정지좌표 αβ
struct Dq        { double d = 0.0, q = 0.0; };           // 회전좌표 dq
}
```

## 3. 변환 수식 (amplitude-invariant)
```
clarke(uvw):                 // abc→αβ, 3입력 amplitude-invariant
  alpha = (2/3)(u - 0.5 v - 0.5 w)
  beta  = (v - w) / √3

park(αβ, θ):                 // αβ→dq
  d =  alpha·cosθ + beta·sinθ
  q = -alpha·sinθ + beta·cosθ

invPark(dq, θ):              // dq→αβ
  alpha = d·cosθ - q·sinθ
  beta  = d·sinθ + q·cosθ

invClarke(αβ):               // αβ→abc, amplitude-invariant (균형 출력)
  u =  alpha
  v = -0.5·alpha + (√3/2)·beta
  w = -0.5·alpha - (√3/2)·beta
```
상수: `1/√3 = 0.5773502691896258`, `√3/2 = 0.8660254037844386`, `2/3 = 0.6666666666666666`.

## 4. API (plant/plant_transform.hpp)
```cpp
namespace plant {
AlphaBeta clarke(const Uvw& uvw);
Dq        park(const AlphaBeta& ab, double thetaElecRad);
AlphaBeta invPark(const Dq& dq, double thetaElecRad);
Uvw       invClarke(const AlphaBeta& ab);
}
```

## 5. plant 데이터 흐름에서의 위치 (드라이브의 거울상)
```
드라이브 → plant:  상전압 Uvw → clarke → park(θ_e) → v_dq
                                                  → [dq 동역학: 전류 적분]  (feat-pmsm-dq-core)
plant → 드라이브:  i_dq → invPark(θ_e) → invClarke → 상전류 Uvw
```
전기각 θ_e = polePairs · mechAngleRad (plant 내부에서 유도).

## 6. 빌드 구조 (CMake)
- `plant_transform.cpp`는 plant 변환 구현. 단위 테스트 `plant_transform_test`에 직접 컴파일.
- `plant_transform_test`: `Tests/test_plant_transform.cpp + plant/plant_transform.cpp`, 링크 `motor_plant`(헤더) + `drive_core`(컨벤션 일치 비교용 FOC_*) + `gtest_main`.

## 7. 단위 테스트 설계 (Test Strategy) — `Tests/test_plant_transform.cpp`
* **ClarkeInvClarkeRoundTrip**: 균형 3상 → clarke → invClarke ≈ 원본.
* **ParkInvParkRoundTrip**: 여러 θ에서 αβ → park → invPark ≈ 원본.
* **FullRoundTrip**: 균형 3상 → clarke→park(θ)→invPark(θ)→invClarke ≈ 원본.
* **BalancedSinusoidGivesConstantDq**: uvw = A·cos(θ-위상) 균형셋 → clarke→park(θ) → d≈A, q≈0 (여러 θ에서 상수 DC).
* **ConventionMatchesDriveCore**: 동일 입력에 대해 plant(double) clarke/park/invPark/invClarke ≈ 코어 `FOC_Clark/Park/InvPark/InvClark`(float) — float 허용오차 내(컨벤션 통일 입증).
