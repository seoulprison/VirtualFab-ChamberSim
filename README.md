# ChamberSim

[![CI](https://github.com/seoulprison/VirtualFab-ChamberSim/actions/workflows/ci.yml/badge.svg)](https://github.com/seoulprison/VirtualFab-ChamberSim/actions/workflows/ci.yml)

**Virtual Fab 시리즈 #2** — 열처리 챔버의 온도 제어(PID) 시뮬레이터입니다. C++20으로 작성합니다.

챔버가 레시피(승온 → 유지 → 냉각)를 따라간 실제 온도 곡선을 [#1 DiffusionSim](https://github.com/seoulprison/VirtualFab-DiffusionSim)에 넣어, 온도에 따라 달라지는 확산계수로 도펀트 분포를 계산합니다.

> 🚧 개발 중 — 챔버 열 모델(`ThermalModel`)까지 구현했습니다. 다음은 PID 제어기입니다.

| 진행 | 내용 |
|---|---|
| ✅ | 저장소 뼈대 (빌드·테스트·CI, DiffusionSim v1.0.0 연결) |
| ✅ | 챔버 열 모델: 1차 열 모델, 명시적 오일러, 히터 출력 포화, 해석해·1차 수렴 검증 |
| ✅ | PI 제어기: P의 정상상태 오차(공식 검증), I로 제거, Reset |
| ✅ | 안티 와인드업 (조건부 적분): 시작 시 포화 오버슈트 378 °C → 25.5 °C |
| ✅ | D 항 (측정값 기준 미분): derivative kick 없음, Reset 시 이전 측정값 초기화 |
| ✅ | 센서: 측정 지연, 정규분포 노이즈 (시드 고정으로 재현 가능) |
| ⬜ | 레시피, 제어 루프, 성능 지표 |

## 결과: PID 제어

조건: 주변 온도(25 °C)에서 목표 1000 °C로 계단 입력, Kp = 50 W/°C, Ki = 0.5 W/(°C·s), dt = 0.1 s, 히터 한계 15 kW

### 센서 지연이 있으면 D 항이 필요해짐

조건: Kp = 200 W/°C, Ki = 2 W/(°C·s), 센서 지연 40 s, 주변 온도에서 목표 1000 °C, 8000 s

| Kd [W·s/°C] | 0 | 2000 | 6000 |
|---|---|---|---|
| 마지막 1000 s 흔들림 [°C] | 67.8 (계속 진동) | 0 (안정) | 39.2 (다시 진동) |

지연이 없을 때 해롭던 D 항이, 지연이 생기자 진동을 없앴습니다. 제어기가 보는 온도는 40초 늦지만 변화 속도는 "빠르게 올라오는 중"임을 알려 주므로, D 항이 미리 출력을 줄여 늦게 보이는 만큼을 일부 보상합니다. 다만 D가 너무 크면 다시 진동합니다. "D 항은 좋다/나쁘다"가 아니라, 대상의 특성(지연 유무)과 게인 크기에 따라 결과가 달라집니다.

### 적분 와인드업

| | 오버슈트 | 최종 온도 |
|---|---|---|
| 안티 와인드업 없음 | 378.4 °C | 1000.0 °C |
| 조건부 적분 | **25.5 °C** | 1000.0 °C |

시작할 때 오차가 커서 히터가 최대 출력(15 kW)에 걸리는데, 제어기가 이를 모르고 적분을 계속 쌓으면 목표에 도착한 뒤에도 출력이 줄지 않습니다. 출력이 한계를 넘고 오차가 같은 방향일 때 적분을 멈추는 조건부 적분으로 오버슈트를 약 1/15로 줄였습니다. (다른 방법으로 역계산(back-calculation)이 있으나, 추가 게인이 필요해 이번에는 쓰지 않았습니다.)

### D 항은 이 대상에서 오버슈트를 줄이지 못함

| Kd [W·s/°C] | 0 | 500 | 1000 | 2000 | 4000 |
|---|---|---|---|---|---|
| 오버슈트 [°C] | 25.5 | 30.7 | 35.8 | 45.6 | 63.8 |

Kd를 키울수록 오버슈트가 오히려 커졌습니다. 현재 열 모델은 지연이 없는 1차 시스템이라 PI만으로 충분한 대상으로 보이며, 가열 중 D 항(음수)이 출력을 최대치 아래로 일찍 내리면서 안티 와인드업 조건이 풀려 적분이 다시 쌓이는 것이 원인으로 추정됩니다. 센서 지연을 추가한 뒤 다시 측정할 예정입니다.

## Virtual Fab 시리즈

| # | 프로젝트 | 내용 |
|---|---|---|
| 1 | [DiffusionSim](https://github.com/seoulprison/VirtualFab-DiffusionSim) | 확산 방정식 수치 해석, 캐시·멀티스레드 성능 |
| 2 | **ChamberSim** | 챔버 열 모델, PID 제어, 레시피 실행 |

## 구조

```
VirtualFab-ChamberSim/
├─ CMakeLists.txt
├─ include/chamber/    # namespace chamber, #include "chamber/X.h"
├─ src/
├─ apps/               # 실험용 실행 파일 (ChamberProcess: 챔버 + 확산 연결)
├─ tests/              # GoogleTest
├─ docs/               # 결과 이미지
└─ .github/workflows/ci.yml
```

| 타깃 | 종류 | 의존성 |
|---|---|---|
| `ChamberCore` | 정적 라이브러리 | 표준 라이브러리만 (DiffusionCore를 모름) |
| `ChamberProcess` | 실행 파일 | ChamberCore, DiffusionCore (v1.0.0) |
| `ChamberTests` | 실행 파일 | ChamberCore, GoogleTest |

제어 코어는 확산 코드를 모르게 두고, 둘을 연결하는 곳은 `ChamberProcess` 하나로 제한했습니다. 뒤 프로젝트(데이터 수집, 장비 통신)가 확산 코드 없이 제어 코어만 가져갈 수 있게 하기 위해서입니다.

## 빌드와 실행

**요구 사항:** CMake 3.21 이상, C++20 컴파일러 (Visual Studio 2022 / GCC 13). DiffusionSim과 GoogleTest는 CMake `FetchContent`로 자동으로 받습니다(첫 구성 시 인터넷 필요).

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
ctest --test-dir build --build-config Release --output-on-failure
```
