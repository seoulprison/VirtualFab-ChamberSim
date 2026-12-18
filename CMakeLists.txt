# PROJECT_IS_TOP_LEVEL을 쓰기 위해 3.21 이상 필요
cmake_minimum_required(VERSION 3.21)

# 프로젝트 이름과 사용 언어(CXX = C++)
project(ChamberSim LANGUAGES CXX)

# C++20 사용, 지원하지 않는 컴파일러면 오류로 멈춤
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# 빌드 옵션
#   이 저장소를 직접 빌드할 때는 기본 ON,
#   뒤 프로젝트(Virtual Fab #3, #4 …)가 가져갈 때는 기본 OFF → 제어 코어만 빌드된다.
option(CHAMBER_BUILD_APPS  "Build experiment executables" ${PROJECT_IS_TOP_LEVEL})
option(CHAMBER_BUILD_TESTS "Build unit tests"             ${PROJECT_IS_TOP_LEVEL})

# 경고 옵션을 한 곳에서 관리 (DiffusionSim과 같은 기준)
function(chamber_set_warnings target)
    if(MSVC)
        # /W4: 높은 경고 수준, /utf-8: 한글 주석·문자열 깨짐 방지
        target_compile_options(${target} PRIVATE /W4 /utf-8)
    else()
        target_compile_options(${target} PRIVATE -Wall -Wextra)
    endif()
endfunction()

include(FetchContent)

# ===== 챔버 제어 코어 =====
# 열 모델·센서·PID·레시피·제어 루프가 들어갈 라이브러리.
# DiffusionCore를 전혀 모른다 → 뒤 프로젝트가 확산 코드 없이 제어 코어만 가져갈 수 있다.
add_library(ChamberCore STATIC
    src/ThermalModel.cpp
    src/PidController.cpp
    src/Sensor.cpp
)
add_library(Chamber::Core ALIAS ChamberCore)

# 헤더는 include/chamber/ 아래 → #include "chamber/X.h" 형태로 포함
target_include_directories(ChamberCore PUBLIC include)
chamber_set_warnings(ChamberCore)

# ===== 실험용 실행 파일 =====
if(CHAMBER_BUILD_APPS)
    # Virtual Fab #1 (확산 시뮬레이터)을 태그로 고정해서 가져온다.
    # 브랜치(main)가 아니라 태그를 쓰므로, DiffusionSim을 고쳐도 이 프로젝트가 갑자기 깨지지 않는다.
    # DiffusionSim은 최상위 프로젝트가 아니므로 계산 코어(Diffusion::Core)만 빌드된다.
    FetchContent_Declare(
        DiffusionSim
        GIT_REPOSITORY https://github.com/seoulprison/VirtualFab-DiffusionSim.git
        GIT_TAG        v1.0.0
        GIT_SHALLOW    ON
    )
    FetchContent_MakeAvailable(DiffusionSim)

    # 레시피 실행 → 온도 기록 → 확산 계산
    # 챔버 제어와 확산을 연결하는 곳은 이 실행 파일 하나뿐이다.
    add_executable(ChamberProcess
        apps/process_main.cpp
    )
    target_link_libraries(ChamberProcess PRIVATE Chamber::Core Diffusion::Core)
    chamber_set_warnings(ChamberProcess)
endif()

# ===== 단위 테스트 (GoogleTest) =====
if(CHAMBER_BUILD_TESTS)
    FetchContent_Declare(
        googletest
        GIT_REPOSITORY https://github.com/google/googletest.git
        GIT_TAG        v1.15.2
        GIT_SHALLOW    ON
    )
    # MSVC: 우리 프로젝트와 같은 런타임(/MD)을 쓰도록 맞춤 (안 하면 링크 에러)
    set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)
    FetchContent_MakeAvailable(googletest)

    enable_testing()

    # 테스트는 제어 코어만 검증한다 (확산 코드는 DiffusionSim 저장소에서 검증)
    add_executable(ChamberTests
        tests/test_main.cpp
    )
    target_link_libraries(ChamberTests PRIVATE Chamber::Core GTest::gtest_main)
    chamber_set_warnings(ChamberTests)

    include(GoogleTest)
    gtest_discover_tests(ChamberTests)
endif()
