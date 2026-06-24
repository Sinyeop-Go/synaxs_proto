# Drive Core — 모든 DAL 경유 충실 루프 Design (feat-drive-core-c 입력단 보강)

## 1. 개요 (Overview)

FOC 폐루프를 **모든 DAL(전류×3·엔코더·VDC·온도·게이트드라이버)을 실제로 경유**하도록 재배선한다.
드라이브 코어를 **순수 C ISR 함수**로 만들고(미래의 `main`/ADC ISR 씨앗), C++ 시뮬 브리지가
plant↔mock 사이의 센서 에뮬레이션을 담당한다. 시뮬의 mock을 그대로 MCU HAL로 교체하는 그림이
**전 채널에서** 성립한다(메모리: sim-must-use-all-dals).

> 배경: `feat-drive-core-c`의 `FocDrive`는 출력단(게이트드라이버)만 seam 경유, 입력단(전류·각)을
> 컨트롤러 입력에 직접 주입(우회)했다. 본 설계가 그 입력단을 정식 DAL 경유로 닫는다.
> **NVM DAL은 모터 구동과 무관 → application 단계로 보류.**

### 1.1 충실한 한 틱 신호 경로

```text
[plant: 모터 물리]  i_uvw [A],  θ_m [rad],  ω_m [rad/s]   (+ 시뮬 제공 Vdc [V], 온도 [°C])
   │
   │  ★ C++ 시뮬 브리지: 물리량 → raw 센서값 역변환 후 mock 주입
   │     i_uvw → ADC카운트×3:  Mock_Current_SetRawAdc(ch, raw)   (ch=U/V/W)
   │     θ_m   → 펄스:          Mock_Encoder_SetRawData(pulse, turns)
   │     Vdc   → ADC카운트:     Mock_VDC_SetRawAdc(raw)
   │     온도  → ADC카운트:     Mock_Temp_SetRawAdc(raw)
   ▼
┌──────────────── 드라이브 코어 ISR (순수 C, = 미래 main/ISR) ────────────────┐
│  for ch in U,V,W: Current_Update(&current[ch]) → actualCurrent[ch] [A]      │ 전류 DAL×3
│  Encoder_Update(&encoder, ts) → actualPositionRad / actualVelocityRadSec    │ 엔코더 DAL
│  Vdc_Update(&vdc) → Vdc_GetVoltage [V]                                       │ VDC DAL
│  Temp_Update(&temp) → OTP/UTP 상태  (보호: 결함 시 게이트 차단)              │ 온도 DAL
│  CurrentControllerInput 채움(전류·θ_e·Vdc) → CurrentController_Update → SVPWM │
│  gateDriver.writeDuty(PwmDuty)                                               │ 게이트드라이버 DAL
└──────────────────────────────────────────────────────────────────────────────┘
   │  ★ C++ 시뮬 브리지: 캡처 듀티 → 상전압(× Vdc) → plant
   ▼
plant.step(상전압, dt)  → 다음 틱
```

가운데 박스는 **하드웨어를 함수포인터로만** 만지는 순수 C. 시뮬=mock 바인딩, MCU=HAL 바인딩,
**박스 코드 불변**. 이 박스가 곧 C로 작성할 `main`/ISR의 본체다.

## 2. 컴포넌트 (Components)

### 2.1 (C, 신규) 드라이브 코어 ISR — `APP/drive_core.{h,c}`

모든 DAL 인스턴스를 묶는 컨텍스트 + 한 주기 ISR 함수. malloc 금지·float·표준 C·정적 상태.

```c
typedef struct {
    CurrentInterface_t   currentUvw[3];   // U,V,W 전류 DAL (배열)
    encoder_t            encoder;         // 엔코더 DAL
    VdcInterface_t       vdc;             // DC 링크 전압 DAL
    TempInterface_t      temp;            // 온도 DAL
    GateDriverInterface_t gateDriver;     // 게이트드라이버 DAL
    CurrentController    controller;      // FOC 전류 제어기
    unsigned             polePairs;       // θ_e = P·θ_m
    float                samplingTimeSec; // 제어 주기 [s]
    float                targetIdAmp;     // d축 전류 지령
    float                targetIqAmp;     // q축 전류 지령 (후일 속도 루프가 구동)
} DriveCore_t;

void DriveCore_Init(DriveCore_t* pCore, /* gains, polePairs, Ts ... */);
/** @brief 한 전류 주기 ISR: 센서 DAL 읽기 → FOC → 게이트드라이버 출력. */
void DriveCore_CurrentIsr(DriveCore_t* pCore);
```

`DriveCore_CurrentIsr` 내부 순서: 전류×3 `Current_Update` → `Encoder_Update(ts)` →
`Vdc_Update` → `Temp_Update`(보호) → `CurrentController_Update` → `writeDuty`.
온도 OTP / VDC OVP·UVP 결함이면 `GateDriver_Disable`(상전압 0 → coast).

### 2.2 (C, 확장) 전류 mock 다채널 — `mocks/mock_current.{h,c}`

현재 단일 정적 `g_mockRawAdc` → **채널 배열**로 확장(3상 독립 주입). 기존 단일채널 테스트
호환을 위해 채널 인자 추가 형태를 정한다(아래 미결 (D)). 채널 식별은 `pInstance`에
채널 인덱스를 실어 `mock_readRaw`가 `g_mockRawAdc[ch]`를 반환.

### 2.3 (C++, 신규/대체) 시뮬 브리지 — `sim/sim_bridge.{hpp,cpp}`

`FocDrive`를 대체. plant 출력 → 센서 raw 주입(역변환), DriveCore ISR 호출,
게이트드라이버 캡처 듀티 → 상전압 → `PlantInput`. `runSimLoop`의 InputProvider 로 노출.
mock 바인딩(`DRIVER_REGISTER`/`register_*_mock`)을 셋업.

### 2.4 센서 역변환 (물리량 → raw) — 브리지 책임

DAL 정변환의 **역**을 적용해, DAL이 다시 읽었을 때 원 물리량이 복원되게 한다(동일 gain/offset).

| 채널 | DAL 정변환 | 브리지 역변환(주입) |
|------|-----------|---------------------|
| 전류 | `amps=(raw-offset)·gain` | `raw=amps/gain+offset` (uint16 clamp) |
| VDC  | `volt=(raw-offset)·gain` | `raw=volt/gain+offset` |
| 엔코더 | `θ=pulse·2π/PPR` | `pulse=round(θ·PPR/2π)` |
| 온도 | NTC 비선형(raw→°C) | **상수 raw 주입**(안전온도 대응값) — 열 모델 없음, DAL 경유만 |

> Vdc·온도는 plant 물리에 없으므로 **시뮬이 상수로 제공**(Vdc=24V, 온도=안전값). 추후 열/전원
> 동역학이 필요해지면 plant나 별도 모델로 승급. 지금은 "DAL을 실제 경유"가 목적.

## 3. DAL 주기 배치 (이 피처)

이 피처는 **단일 주기**(모든 DAL을 매 틱 경유)로 충실 경로를 먼저 닫는다. 멀티레이트
(전류 16k / 속도 8k / 위치 4k 데시메이션, 온도·VDC 저속 모니터링)는 다음 **M4**에서 얹는다.

## 4. 빌드 (CMake)

- `drive_core` 라이브러리에 `Control/drive/drive_core.c` 추가(+ include dir).
- `sim_runner` / 신규 `sim_bridge_test` 소스에 `sim/sim_bridge.cpp` + `mocks/mock_current.c`·
  `mock_encoder.c`·`mock_vdc.c`·`mock_temp.c`·`mock_gatedriver.c` + plant cpp + `drive_core` 링크.

## 5. 검증 (TDD 계획 — RED→GREEN)

`Tests/test_sim_bridge.cpp` (sim 측, gtest):

| 케이스 | 검증 |
|--------|------|
| `CurrentInjectRoundTripPerPhase` | 3상 amps 주입 → DAL `Current_Update` → 원 amps 복원(채널 독립) |
| `EncoderInjectRoundTrip` | θ_m 주입 → Encoder DAL → 원 각 복원 |
| `VdcInjectRoundTrip` | Vdc 주입 → VDC DAL → 원 전압 복원 |
| `AllDalsExercisedEachTick` | 한 틱에 전류×3·엔코더·VDC·온도·게이트드라이버 readRaw/writeDuty 호출됨 |
| `CurrentLoopTracksTargetIqViaDal` | 전류 루프가 DAL 경유로도 i_q 지령 추종(0.2A, 오차<0.03) |
| `OverTempDisablesGate` | 온도 OTP 주입 → 게이트 차단 → 회전 중 plant coast |
| `UnderVoltageDisablesGate` | Vdc UVP 주입 → 게이트 차단 → coast |

`mock_current` 다채널 단위검증은 기존 `current_test`에 채널 케이스 추가 또는 신규.

## 6. 결정 확정 (Decisions — 확정)

| # | 항목 | 결정 |
|---|------|------|
| (A) | C 드라이브 코어 위치 | **`APP/drive_core.{h,c}`** (새 하위폴더 없이 APP 폴더에 직접) |
| (B) | `FocDrive` 처리 | **`sim/sim_bridge`로 대체** — `foc_drive.{hpp,cpp}`·`test_foc_drive.cpp`·`foc_drive_test` 타깃·설계문서 `drive-core-c.md` 전부 제거 |
| (C) | feature 부기 | **`feat-drive-core-c` 재오픈**(입력단 미완 보강) |
| (D) | 전류 mock 다채널 API | **`Mock_Current_SetRawAdc(channel, raw)`로 변경** + 기존 `current_test` 호출부 갱신 |

## 7. 범위 밖 (Out of Scope)

- 멀티레이트 데시메이션/스케줄러(전류16k·속도8k·위치4k) → **M4 `feat-discrete-timing`**
- 속도·위치 PI 캐스케이드 → `feat-cascade-loops`
- DS402 상태머신, NVM(파라미터 저장) → application 단계
- 열·전원 동역학 모델(현재 Vdc·온도는 상수 주입)
