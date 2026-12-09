# BCKYRD: working notes

Read this at the start of every task in this repo. Then read `notes/PLAN.md` (the spec, every step and test, and where we are) and `notes/NEXT.md` (the prompt for the next session) if they exist: they are local only, not in the repo. Otherwise start from README.md and the GitHub issues: https://github.com/ed-una/bckyrd/issues.

## What BCKYRD is

A backyard ultra race clock for the UNA watch. A yard starts every "yard time" from the race start; the runner must finish the loop and close the yard before the next bell, or they are out. The watch keeps the official clock, shows what the runner needs (time left, the pace needed, rest until the next bell), warns before each bell, and records the race as a FIT activity.

It started as a copy of the SDK's RunLVGL example and keeps its logic and safety: sensors, GPS, FIT recording, the summary, hold-to-confirm, the buzzer timing, Run Alerts (pace and HR) and lap compare. The rules below and `gui/theme/Theme.hpp` are the design system.

1.0.0 is the first public release (9 December 2026). There is no splash: the app opens straight to Home.

## Working rules

- Work only inside `bckyrd\`. Never modify `%USERPROFILE%\una-sdk` or `%USERPROFILE%\una-kernel-public`.
- The watch: install only with `una_watch install`. Never write, copy or delete files on the watch's USB drive any other way; copying files off is fine. `logToFile` stays on and Developer stays on: don't change either.
- The maintainer commits and pushes. At the end of each piece of work, list the files changed and give the exact git commands with `-m` messages. Don't commit.
- Explain things in plain English. Anything that changes how the app behaves for a runner is the maintainer's call: ask first, with a short explanation and a recommendation.
- House style for everything written here (docs, comments, strings on screen): no em dashes, plain words, full sentences.
- Keep the host tests passing and add tests for new logic. Every string on screen goes into `Tests/Host/Glyphs_test.cpp`, measured in the face and width it is drawn in.
- Build for the watch and the simulator (normal and test builds) at the end of every step.

## Race rules that the code must keep

- Every bell is worked out from the race start: bell n = start + n x yard time. Never add yard times up one by one.
- The clock never stops: no pause.
- Ending or discarding a race always needs hold-to-confirm. No single-press end.
- Distances are 32-bit everywhere (a 16-bit metre count stops at 65.5 km).
- "At distance" closes a yard only on filtered GPS distance (a step implying more than 8 m/s is ignored), and never sooner than the loop could physically be run.
- Warnings always buzz and beep (when on): never a silent warning.

## Hardware limits (these beat any design idea)

Details in the SDK's `Docs/Tutorials/RunLVGL/ARCHITECTURE.md`, sections Display, Memory and Assets.

- **64 colours** (ABGR2222, four levels a channel): no gradients, soft shadows or subtle greys.
- **10 frames a second**: keep motion small and short.
- **Round screen**: nothing important near the edges or the corners of the square.
- **Memory**: the GUI runs from SRAM (`GUI_RAM_LENGTH` 900K, LVGL pool 36 KB here, GUI stack 12 KB, both measured with a third or more to spare; the whole GUI image must fit one free piece of the watch's memory, so keep it small); the service stack is the default 10 KB, so large buffers are static. Draw with LVGL primitives, not bitmaps. Every font face costs memory.
- **Messages** between the service and the GUI must fit 256 bytes (keep the payload within 216 so it holds in the simulator too); `Commands.hpp` checks each at compile time.
- **Four buttons, no touch**: L1 top left, L2 bottom left, R1 top right, R2 bottom right, with long presses for holds.

Design rules: all text white, or black on a filled pill; greys for shapes only; no text under 14 px; colour is never the only cue; button hint arcs at the screen edges on every screen.

## What the kernel does (checked in the source, December 2026)

- **Charging from a wall charger** leaves the app running and on screen (`enUsbChargingScreen` is false). **A computer that mounts the watch's drive stops every app**, whatever the app asks.
- **After a restart** nothing reopens BCKYRD by itself; the runner opens it again and it resumes from the saved race state.
- **FIT files** can't be continued after a restart: each restart starts a new file.
- **Units** come from the watch once, when the screens start (`RequestSystemSettings`).

## Where things are

| Path | What's in it |
|---|---|
| `Software\Libs\` | The service: pure C++ engine and `Service.cpp` (sensors, FIT, files). `SafeFile.hpp` saves files atomically. |
| `Software\Apps\LVGL-GUI\` | The screens, theme (`gui/theme/Theme.hpp`), components (`gui/widgets/Ui.hpp`, `RaceUi.hpp`), fonts and the PC simulator. Race screens in `gui/src/screens/race/`, their text in `gui/race/` (`RaceStrings`, `RaceFormat`, `RaceLayout`, `RaceView`), the design gallery in `gui/gallery/`. |
| `Software\Apps\BCKYRD-CMake\` | The watch build: name, App ID, stack and RAM, and the `BCKYRD_TEST_YARDS` option. |
| `Tests\Host\` | Host unit tests: SafeFile, and the glyph test with `FontMetrics.hpp` (every race string at its worst case, in the face and box `RaceLayout.hpp` gives it). `fixtures\left-off-race.bin` is a made-up rc1 race file, written by `fixtures\make_left_off_race.py`. |
| `notes\` | Local only, ignored by git, so not in the repo: `PLAN.md` and `NEXT.md`, if this PC has them. |
| `Design\` | `screens.png` (the README's eight screens, from `gallery\make_screens_image.py`); `gallery\` (gallery script, contact sheet tools, the watch screenshots and sheet, the watch test's screenshots in `watch-race\` and `race-test-sheet.png`, the rc3 watch session's in `watch-rc3\` and `rc3-watch-sheet.png`); `icons\` (`make_icons.py`, which draws the launcher icon, and its preview). |
| `Resources\` | The launcher icons (`icon_30x30.png`, `icon_60x60.png`): icon A, the lap clock, from `Design\icons\make_icons.py`. |

App ID `91ADDA1D7BF2A0B3`, issued by the UNA app store (apps.unawatch.com) and used from 1.0.1, set in `BCKYRD-CMake/CMakeLists.txt` and `LVGL-GUI/simulator/CMakeLists.txt`; they must agree, and it must never change again (the phone app matches new versions to the installed app by it). 1.0.0 used a local ID, `FB9E66CA40187BD9`. The store manifest is `app-manifest.json` at the repo root.

## Build and test

The tools on the build PC (checked 3 December 2026): the Arm GCC 14.3.rel1, CMake 4.3 and Ninja that come with STM32CubeIDE 2.2 (`C:\ST\STM32CubeIDE_2.2.0\...\plugins\...\tools\bin`), Visual Studio Community 2026 (C++) for the simulator and the host tests, Python 3.14 as `python` (or `py`) with `pyelftools`, `Pillow` and `pyserial` installed (`python -m pip install --user -r $env:UNA_SDK\Utilities\Scripts\app_packer\requirements.txt pyserial`). All on the user PATH; `UNA_SDK=%USERPROFILE%\una-sdk`. `python3` is the Microsoft Store stub, so pass the real interpreter when configuring a watch build.

The version number needs Git for Windows' `bash`. On this PC the `bash` found first on PATH is the WSL stub in `WindowsApps`: the SDK's version script then fails and the build is wrongly named `1.0.0`. Until `C:\Program Files\Git\bin` is put ahead of `WindowsApps` in the user PATH, start each build session with `$env:Path = "C:\Program Files\Git\bin;" + $env:Path` (and reconfigure with `--fresh` if a build folder was configured without it).

(Another setup that works: the Arm toolchain in `%LOCALAPPDATA%\arm-gnu\bin`, and CMake and Ninja from pip.)

From `bckyrd\`, in PowerShell:

```powershell
# Host tests
cmake -S Tests/Host -B Tests/Host/build -G "Visual Studio 18 2026"
cmake --build Tests/Host/build --config Debug
ctest --test-dir Tests/Host/build -C Debug --output-on-failure

# Watch (.uapp lands in build\ and Output\)
$py = (Get-Command python).Source
cmake -S Software/Apps/BCKYRD-CMake -B build -G Ninja "-DUNA_PYTHON_EXECUTABLE=$py"
cmake --build build
# Test build with the 3 minute yard
cmake -S Software/Apps/BCKYRD-CMake -B build-test -G Ninja "-DUNA_PYTHON_EXECUTABLE=$py" -DBCKYRD_TEST_YARDS=ON
cmake --build build-test

# Simulator (32-bit: it uses the SDK's 32-bit SDL2), normal and test
cmake -S Software/Apps/LVGL-GUI/simulator -B Software/Apps/LVGL-GUI/simulator/build -G "Visual Studio 18 2026" -A Win32
cmake --build Software/Apps/LVGL-GUI/simulator/build --config Debug
cmake -S Software/Apps/LVGL-GUI/simulator -B Software/Apps/LVGL-GUI/simulator/build-test -G "Visual Studio 18 2026" -A Win32 -DBCKYRD_TEST_YARDS=ON
cmake --build Software/Apps/LVGL-GUI/simulator/build-test --config Debug
```

- The design gallery (every screen with sample values, L1/L2 to step through): add `-DBCKYRD_DESIGN_GALLERY=ON` in its own build folders, `build-gallery` for the watch and `Software/Apps/LVGL-GUI/simulator/build-gallery` for the simulator. Then `py Design/gallery/make_gallery_script.py` (after adding a page to `GalleryPages.hpp`), run `Design/gallery/gallery.txt` in the simulator or with `una_watch run ... --launch BCKYRD`, and `py Design/gallery/make_contact_sheet.py <shots> <out.png>`.
- Write C++ source with the editor tools, not a shell heredoc: a heredoc turned the C escape for a zero character (backslash, zero) into a real NUL byte twice, which GCC accepts silently and MSVC rejects.
- The simulator runs headless from its `bin` folder: `BCKYRDSimulator.exe --headless --script run.txt --out <dir> --fs-root <fresh dir>` (skill `una-simulator`).
- The watch: `py $env:UNA_SDK\Utilities\Scripts\una_watch\una_watch.py install build\BCKYRD_<version>.uapp` (skill `una-test-on-watch`).
- Version: untagged builds are `0.0.0-dev`. A release passes `"-DBUILD_VERSION=1.0.0"` (keep the quotes in PowerShell) in a fresh build folder, or is built from a commit tagged `apps-v1.0.0`. The GitHub release tag is `v1.0.0`, which the SDK's version script does not read (`una-app.cmake` asks it for `apps-v*` tags only), so always pass `BUILD_VERSION` for a release.
- Windows' 260-character path limit breaks the Visual Studio builds in deep folders; this repo's paths are fine, the session scratchpad is not.
