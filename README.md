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
| ⬜ | 안티 와인드업, 측정값 미분 (현재 PI는 시작 시 포화로 약 378 °C 오버슈트) |
| ⬜ | 아레니우스 확산계수 연결, 고온 안정성 실험 |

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
