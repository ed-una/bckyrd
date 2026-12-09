# BCKYRD

A backyard ultra race clock for the UNA Watch: it keeps the official clock, tells you the pace you need, and warns you before every bell.

![Eight BCKYRD screens on the watch: Home, a lap in progress, the rest, lap done, the 5 minute warning, GO, OUT and the race summary](Design/screens.png)

**What a backyard ultra is:** every lap (a "yard", 6.706 km) starts on the hour, and you must finish it before the next bell. Rest in whatever time is left, go again at the bell, and the last runner still going wins.

BCKYRD was built for N55 Collective's backyard ultra, and Tom ran it. [See the race on Instagram](https://www.instagram.com/p/DgseXYPiGnP/).

## Features

- **The official clock.** Every bell is worked out from the race start, so the watch never drifts from the race director's clock. There is no pause: the clock never stops.
- **What you need, on one screen.** In a lap: the time left, NEED (the pace that still makes the bell), your pace, the race total and the battery. In a rest: the time to the bell, laps done, your last lap and your heart rate.
- **Warnings you can't miss.** A full screen with a buzz and a beep 5 minutes and 1 minute before each bell, a 10 second countdown, then GO.
- **Finish a lap with one press** (R1), and undo it within 10 seconds. Or let the watch finish it at the lap distance, on filtered GPS that ignores jumps.
- **OUT, done properly.** Miss a bell and the watch says so. Keep going unofficially, end the race, or, if the watch got it wrong (it went flat or missed your press), choose "I'm still in".
- **Starts the way races start:** Start now (it rounds to the nearest minute, to match the bell), at the next full hour, or at a time you set.
- **A race length** of 6, 12, 24, 36 or 48 hours, or no limit. After the last lap the watch shows FINISHED and saves the race.
- **Survives the real world.** A restart, a flat battery or leaving the app: open BCKYRD again and the race carries on from its start time, with every lap kept.
- **Battery help.** The battery level on the race screens, a "Charge in this rest" prompt under 40% and 20%, and GPS switched off in the rests to save power.
- **Every lap recorded.** Lap pages during and after the race, a summary, the last race on the home screen, and a FIT file with a lap for each run and each rest, for Strava and other apps.
- **Run alerts** for pace and heart rate, km or miles, and lap distances from 1 to 10 km.

The one-page guide for race day is [RACE_DAY.md](RACE_DAY.md).

## Install

Install from the UNA app store in the UNA phone app (search BCKYRD). It needs watch firmware 1.4.0 or newer.

### Or from a computer

You need a UNA Watch and a computer with a USB cable. Download `BCKYRD_1.0.1.uapp` from the [1.0.1 release](https://github.com/ed-una/bckyrd/releases/tag/v1.0.1), then install it one of these two ways.

#### `una_watch install` (firmware 1.8.0-rc1 or newer)

This needs watch firmware **1.8.0-rc1 or newer**. Developer mode, which the install needs, first came in watch firmware 1.8.0-rc1 (a pre-release, 7 December 2026, in [una-kernel-public's releases](https://github.com/UNAWatch/una-kernel-public/releases)). On firmware 1.7.0 or older there is no Developer item in Settings > Device: copy the app by hand instead (below).

1. On the watch, turn on **Developer** in Settings > Device.
2. Plug the watch into the computer and install BCKYRD with the UNA SDK's `una_watch` tool (it needs Python and `pip install pyserial`):

   ```
   python una-sdk/Utilities/Scripts/una_watch/una_watch.py install BCKYRD_1.0.1.uapp
   ```

   The watch restarts. Open BCKYRD from the app list (the top right button).

The tool puts the app where the watch expects it, checks the copy on the watch and restarts the watch for you. To update, install the new `.uapp` the same way.

#### Any firmware: copy by hand

1. Plug the watch into the computer. Its drive opens (named `UNA WATCH` on most watches).
2. Copy `BCKYRD_1.0.1.uapp` into `Apps/BCKYRD/` on the watch's drive. Make the `BCKYRD` folder if it isn't there. When updating, delete the older `.uapp` in that folder after copying the new one: the folder must hold only one. Leave the other files in it alone (your settings and races).
3. **On a Mac**, run `dot_clean -m "/Volumes/UNA WATCH"` in Terminal before ejecting. macOS leaves hidden `._` files on the drive, and they can stop the app loading.
4. Eject the watch's drive, then unplug.
5. Restart the watch: it finds new apps only when it starts. Open BCKYRD from the app list (the top right button).

## Build from source

BCKYRD builds against the [UNA SDK](https://github.com/UNAWatch/una-sdk). It has been built on Windows; the steps for the tools are in the SDK.

1. Clone the SDK with its submodules, and set `UNA_SDK` to its folder.
2. Install the SDK's tools: the Arm GNU toolchain (GCC 14), CMake, Ninja, and Python with the SDK's `Utilities/Scripts/app_packer/requirements.txt`. The version number needs Git's `bash` on the PATH.
3. From this folder:

   ```
   cmake -S Software/Apps/BCKYRD-CMake -B build -G Ninja "-DBUILD_VERSION=1.0.0"
   cmake --build build
   ```

   The `.uapp` lands in `build/` and `Output/`. On Windows, where `python3` is often the Microsoft Store stub, also pass `"-DUNA_PYTHON_EXECUTABLE=<path to python.exe>"`.

Other builds: `-DBCKYRD_TEST_YARDS=ON` adds a 3 minute lap so a whole race can be tested in minutes, and `-DBCKYRD_DESIGN_GALLERY=ON` opens on a gallery of every screen. The host tests (`Tests/Host/`, with Visual Studio or any C++17 compiler and CMake) cover the race clock, the distance filter, the saved race, the settings, and a glyph test that checks every string on screen fits its space. The PC simulator is in `Software/Apps/LVGL-GUI/simulator/`. [CLAUDE.md](CLAUDE.md) has every command.

## Known limits

- **About 12 hours of battery with GPS on.** Charge in the rests from a power bank (about 20 minutes gives 3 hours of racing).
- **Charge from a wall plug or a power bank, never a computer.** A computer that opens the watch's drive stops every app. The race is saved: unplug, and open BCKYRD again.
- **After a restart, open BCKYRD yourself.** The watch does not reopen it. Each restart starts a new FIT file; the race on the watch stays one race.

Open work is in the [issues](https://github.com/ed-una/bckyrd/issues). Ran a race with BCKYRD? Please tell us how it went with a **Race report**: what worked, what didn't, and your FIT file if you can share it.

## Licence

BCKYRD is released under the [MIT licence](LICENSE), copyright UNA Watch Ltd. The Poppins fonts built into the app are under the SIL Open Font License ([OFL.txt](Software/Apps/LVGL-GUI/assets/fonts/OFL.txt)), and LVGL under its own MIT licence: see [THIRD-PARTY-NOTICES.md](THIRD-PARTY-NOTICES.md). UNA and UNA Watch are trademarks of UNA Watch Ltd.
