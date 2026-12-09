# BCKYRD host (PC) unit tests.
#
# Follows the SDK's Docs/unit-testing.md harness, but lives in the app so the
# SDK stays untouched: GoogleTest, the kernel test doubles and the SDK sources
# come from $ENV{UNA_SDK}; only BCKYRD's own code is tested.
#
#   cmake -S Tests/Host -B Tests/Host/build -G "Visual Studio 18 2026"
#   cmake --build Tests/Host/build --config Debug
#   ctest --test-dir Tests/Host/build -C Debug --output-on-failure
#
# The first configure downloads GoogleTest (pinned by the SDK) into the build
# folder, which is git-ignored.
cmake_minimum_required(VERSION 3.21)
project(bckyrd-host-tests CXX C)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if("$ENV{UNA_SDK}" STREQUAL "")
    message(FATAL_ERROR "UNA_SDK environment variable is not set. Point it at the SDK root.")
endif()
set(UNA_SDK_ROOT "$ENV{UNA_SDK}")
set(APP_LIBS "${CMAKE_CURRENT_LIST_DIR}/../../Software/Libs")
set(APP_GUI  "${CMAKE_CURRENT_LIST_DIR}/../../Software/Apps/LVGL-GUI")

include("${UNA_SDK_ROOT}/Tests/Host/cmake/FetchGoogleTest.cmake")

# Warnings for our code only, after GoogleTest is set up.
if(MSVC)
    add_compile_options(/W4 /utf-8)
else()
    add_compile_options(-Wall -Wextra -Wpedantic)
endif()

add_executable(bckyrd-host-tests
    Glyphs_test.cpp
    SafeFile_test.cpp
    RaceClock_test.cpp
    DistanceFilter_test.cpp
    RaceRecord_test.cpp
    RaceSettings_test.cpp
    LeftOffRace_test.cpp

    # BCKYRD code under test
    "${APP_LIBS}/Sources/SafeFile.cpp"
    "${APP_LIBS}/Sources/RaceClock.cpp"
    "${APP_LIBS}/Sources/DistanceFilter.cpp"
    "${APP_LIBS}/Sources/RaceRecord.cpp"
    "${APP_LIBS}/Sources/RaceSession.cpp"
    "${APP_LIBS}/Sources/RaceSettings.cpp"
    "${APP_GUI}/gui/src/race/RaceFormat.cpp"   # race text, plain snprintf

    # SDK support, as in the SDK's own Tests/Host project
    "${UNA_SDK_ROOT}/Tests/Host/support/KernelTestDoubles.cpp"
    "${UNA_SDK_ROOT}/Libs/Source/UnaLogger/Logger.cpp"
)

target_include_directories(bckyrd-host-tests PRIVATE
    "${APP_LIBS}/Header"
    "${APP_GUI}/gui/include"          # gui/Strings.hpp: plain strings, no LVGL
    "${UNA_SDK_ROOT}/Tests/Host/support"
    "${UNA_SDK_ROOT}/Libs/Header"
)

target_link_libraries(bckyrd-host-tests PRIVATE GTest::gtest_main)

# The glyph tests read the widths from the app's own font files. The race
# file test reads fixtures/left-off-race.bin as it is.
target_compile_definitions(bckyrd-host-tests PRIVATE
    BCKYRD_FONT_DIR="${APP_GUI}/assets/fonts"
    BCKYRD_FIXTURE_DIR="${CMAKE_CURRENT_LIST_DIR}/fixtures")

if(MSVC)
    # MSVC flags every strncpy/snprintf as "unsafe"; the app and SDK use the
    # bounded forms deliberately (they must also build with the ARM toolchain).
    target_compile_definitions(bckyrd-host-tests PRIVATE _CRT_SECURE_NO_WARNINGS)
endif()

enable_testing()
add_test(NAME bckyrd-host-tests COMMAND bckyrd-host-tests)
