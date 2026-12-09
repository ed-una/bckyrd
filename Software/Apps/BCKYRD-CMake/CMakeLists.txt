# BCKYRD -- a backyard ultra race clock for the UNA watch.
#
# Started as a copy of the SDK's RunLVGL example (Examples/Apps/RunLVGL):
# the Run activity app with its GUI process built on LVGL.
#
# Watch build:  cmake -S Software/Apps/BCKYRD-CMake -B build -G Ninja
#               cmake --build build
# Test build:   add -DBCKYRD_TEST_YARDS=ON (in its own build folder).
cmake_minimum_required(VERSION 3.21)
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/build")

# App configuration
set(APP_NAME "BCKYRD")
set(APP_USER_NAME "BCKYRD")
set(APP_FILE_NAME "BCKYRD")
set(APP_TYPE "Activity")
set(DEV_ID "UNA")
# The App ID apps.unawatch.com issued for BCKYRD (from 1.0.1). It must never
# change, and must match LVGL-GUI/simulator/CMakeLists.txt.
set(APP_ID "91ADDA1D7BF2A0B3")
set(RESOURCES_PATH "${CMAKE_CURRENT_SOURCE_DIR}/../../../Resources")
set(OUTPUT_PATH "${CMAKE_CURRENT_SOURCE_DIR}/../../../Output")
set(LIBS_PATH "${CMAKE_CURRENT_SOURCE_DIR}/../../Libs")
set(GUI_PATH "${CMAKE_CURRENT_SOURCE_DIR}/../LVGL-GUI")

if("$ENV{UNA_SDK}" STREQUAL "")
    message(FATAL_ERROR "UNA_SDK environment variable is not set. Run SDK/Utilities/Scripts/set-una-sdk-env.ps1 or set UNA_SDK to the SDK root.")
endif()

# Includes all build steps and required tools
# Sets toolchain before project
include($ENV{UNA_SDK}/cmake/una-app.cmake)

# Includes sets: SCRIPTS_PATH,
# UNA_SDK_SOURCES_COMMON, UNA_SDK_SOURCES_SERVICE, UNA_SDK_SOURCES_GUI_LVGL,
# UNA_SDK_INCLUDE_DIRS_COMMON, UNA_SDK_INCLUDE_DIRS_SERVICE, UNA_SDK_INCLUDE_DIRS_GUI_LVGL,
# UNA_SDK_DEFINES_GUI_LVGL
include($ENV{UNA_SDK}/cmake/una-sdk.cmake)

# Includes LIBS_SOURCES, LIBS_INCLUDE_DIRS
include(${LIBS_PATH}/libs.cmake)

# Includes GUI_APP_SOURCES, GUI_APP_INCLUDE_DIRS
include(${GUI_PATH}/lvgl-gui.cmake)

project(${APP_NAME})

# Set up version
una_app_setup_version(BUILD_VERSION ${CMAKE_CURRENT_SOURCE_DIR})

# Build service
set(SERVICE_SOURCES
    ${LIBS_SOURCES}
    ${UNA_SDK_SOURCES_COMMON}
    ${UNA_SDK_SOURCES_SERVICE}
)
set(SERVICE_INCLUDE_DIRS
    ${LIBS_INCLUDE_DIRS}
    ${UNA_SDK_INCLUDE_DIRS_COMMON}
    ${UNA_SDK_INCLUDE_DIRS_SERVICE}
)
una_app_build_service(${APP_NAME}Service.elf)

# The test build: adds a 3 minute yard time, so a whole race can be run on the
# watch in minutes. Never for a release. Both processes see the flag, and the
# simulator's CMakeLists.txt has the same option.
option(BCKYRD_TEST_YARDS "Test build: add a 3 minute yard time" OFF)
if(BCKYRD_TEST_YARDS)
    message(STATUS "BCKYRD_TEST_YARDS: ON (test build, not for release)")
    target_compile_definitions(${APP_NAME}Service.elf PRIVATE BCKYRD_TEST_YARDS=1)
endif()
# The FIT size test: the service fills the race's FIT file with a 24 hour
# race's records (86400) in the first minutes, to time how long ending the race
# takes. A measurement build only (build-fitsize), with BCKYRD_TEST_YARDS.
option(BCKYRD_FIT_SIZE_TEST "Measurement build: a 24 hour race's FIT records" OFF)
if(BCKYRD_FIT_SIZE_TEST)
    message(STATUS "BCKYRD_FIT_SIZE_TEST: ON (measurement build, not for release)")
    target_compile_definitions(${APP_NAME}Service.elf PRIVATE BCKYRD_FIT_SIZE_TEST=1)
endif()

# Build GUI (LVGL)
set(GUI_SOURCES
    ${GUI_APP_SOURCES}
    # The shared race code the screens use (the rest of Libs is the service's).
    ${LIBS_PATH}/Sources/RaceSettings.cpp
    ${UNA_SDK_SOURCES_COMMON}
    ${UNA_SDK_SOURCES_GUI_LVGL}
)
set(GUI_INCLUDE_DIRS
    ${LIBS_INCLUDE_DIRS}
    ${UNA_SDK_INCLUDE_DIRS_COMMON}
    ${UNA_SDK_INCLUDE_DIRS_GUI_LVGL}
    ${GUI_APP_INCLUDE_DIRS}
)
set(GUI_COMPILE_DEFINITIONS
    ${UNA_SDK_DEFINES_GUI_LVGL}
    # A 36 KB LVGL pool (about 34 KB usable). Measured in December 2026: the
    # pool peaks at about 21 KB on the watch over a test race and at about
    # 22 KB across every gallery page, so a third of it stays free. It was
    # 56 KB for RunLVGL's Track screen, which BCKYRD no longer has, and the
    # smaller image opens more reliably. The simulator's CMakeLists.txt sets
    # the same.
    "LV_MEM_SIZE=(36U*1024U)"
)
# Frame timing in the syslog, one line per 100 kernel ticks (see the LVGL port).
# For measuring, not for shipping: cmake -DBCKYRD_FRAME_STATS=ON ...
option(BCKYRD_FRAME_STATS "Log frame timing statistics from the GUI process" OFF)
if(BCKYRD_FRAME_STATS)
    list(APPEND GUI_COMPILE_DEFINITIONS UNA_LVGL_FRAME_STATS=1)
endif()
if(BCKYRD_TEST_YARDS)
    list(APPEND GUI_COMPILE_DEFINITIONS BCKYRD_TEST_YARDS=1)
endif()
# Design gallery: the app opens straight into a gallery of
# every screen with fixed sample values; L1 and L2 step through the pages.
# For design review only, never for a runner: build it in its own folder.
option(BCKYRD_DESIGN_GALLERY "Design build: open into the screen gallery" OFF)
if(BCKYRD_DESIGN_GALLERY)
    message(STATUS "BCKYRD_DESIGN_GALLERY: ON (design gallery, not for release)")
    list(APPEND GUI_COMPILE_DEFINITIONS BCKYRD_DESIGN_GALLERY=1)
endif()
# LVGL's software renderer recurses deeper than TouchGFX; give the GUI task
# more stack than the 10 KB default. Measured in December 2026 ('dev mem'):
# at most 5.7 KB used, on every gallery page and during a test race, so 12 KB
# leaves over half free. It was 24 KB; the smaller image opens more reliably.
set(GUI_STACK_SIZE "12*1024")
# The GUI image (LVGL + fonts + icons + screens) is larger than a TouchGFX one;
# the default 600K linker region is too tight. The kernel allocates only what
# the image actually needs, so this is a ceiling, not a reservation.
set(GUI_RAM_LENGTH "900K")
una_app_build_gui(${APP_NAME}GUI.elf)

# Build the complete app using SDK functions
una_app_build_app()
