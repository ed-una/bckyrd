# Watch and simulator test tools

Python scripts for step 4's tests on the watch. They drive the watch through the SDK's
`una_watch.py` (`$env:UNA_SDK\Utilities\Scripts\una_watch`), so the watch must be plugged
in with Developer on. They never write to the watch's drive: `copy_fits.py` and
`list_apps.py` open it read only and close it again. Opening the drive stops every app
on the watch, as plugging into a computer does.

| Script | What it does |
|---|---|
| `watch_race.py OUTDIR [--dry]` | The whole race on the watch (test build, 3 minute laps): Settings, 40 s idle on New race, a start time 7 minutes ahead (so the 5 min warning comes), finish lap 1 and undo, REST, the lap list, lap 2, lap 3 missed for OUT, Keep going, end and save, summary, lap list, Home. Writes a GPS replay track and the script, then runs it (about 22 minutes). It presses R1 five times on "Start every", so set "Start every" to 60 min first. Screenshots in `OUTDIR\shots`. |
| `race_length.py OUTDIR STEP` | Race length (test build, 3 minute laps, the 9 minute race), one step at a time: `look` (screenshot Start every and Race length, change nothing), `set` (3 min and 9 min, from 60 min and No limit), `finish` (laps 1 to 3 closed by R1: FINISHED, the summary, the lap list, Home; about 7 minutes), `out` (lap 3 missed: OUT with End race only, L1, L2 and R1 doing nothing, hold R1 for the summary; about 10 minutes), `reset` (back to 60 min and No limit). After `finish`, check the FIT with `fit_vs_summary.py --laps 5`. Writes its own replay track. |
| `restart_and_drive.py OUTDIR TRACK.csv [LAP_MIN [RACE_START_EPOCH]]` | Tests 4 and 5: sets "Start every" to LAP_MIN (3 in the test build, 15 in a release), starts a race now, finishes lap 1, restarts the watch, relaunches (Race resumed), opens the drive across the bell, closes it, relaunches (lap 2), finishes lap 2, ends and saves, and puts "Start every" back to 60 min. Start with "Start every" at 60 min. `TRACK.csv` is any replay track, such as the one `watch_race.py` writes. RACE_START_EPOCH (the log's "Race set up: start N") picks up at the restart with a race already running. If BCKYRD fails to open after the drive closes ("Not enough memory"), the later steps press buttons on the watch face: check the c screenshots. |
| `leave_reopen.py OUTDIR` | Starts a race (with "Start every" at 60 min it stays lap 1), then 5 times leaves BCKYRD for the watch face, waits 5 s, 30 s, 1, 2 and 3 min and reopens it; then twice opens and closes the watch's drive (as `copy_fits.py` does) and reopens it at once, restarting the watch if that fails. Before each reopen it reads the watch's memory (`dev mem`); after it, the log for "Not enough memory to start this app" (the kernel's "no room for a ... byte image; largest free is ...") and "Race resumed". The table goes to `results.csv`. Discards the race at the end. |
| `memory.py OUTDIR TRACK.csv` | Test 7: starts a race with GPS replay and HR, shows RUN and THIS LAP, reads the watch's memory three times (`mem.json`), then discards the race. |
| `fit24.py OUTDIR [case2]` | Test 3 (FIT size build, "Start every" 60 min): starts a race and waits for the 24 hour fill (86400 records; about 90 s), then End and save from the race menu (case 1, the log's "FIT file saved in N ms"); then a second race, stops and reopens BCKYRD so its new file fills, and opens the watch's drive so the kernel stops it with the file open (case 2, timed to the drive appearing). Copies the newest FIT files off. With `case2` it runs only case 2, on a race already running. Discards case 2's race at the end: check that `case2-f-home.png` shows Home. |
| `copy_fits.py DESTDIR` | Copies every FIT file off the watch (newest 40). |
| `list_apps.py` | Counts the apps on the watch's drive and lists BCKYRD's folder. |
| `fit_vs_summary.py FILE.fit [--sec N] [--m N] [--laps N]` | Checks a FIT file with `fitparse` (`py -m pip install --user fitparse`): laps back to back, laps adding up to the session, and the session against the summary screen. |
| `fitcheck.py FILE.fit` | The same file read without any library (CRC, header, laps, session). |
| `rc3_session.py OUTDIR STEP` | The rc3 watch session (test build, 3 minute laps), one step at a time: `look`, `set3`, `gpsrests`, `snap` (Start now at :20 and :45), `race` (battery 35 and 15, charging, a restart across a bell, OUT, "I'm still in", Keep going and R1, end and save; about 25 minutes), `amber`, `restart`, `discard`, `reset60`. Injects the battery level and charging state with `dev sensor`. Screenshots in `OUTDIR\shots`. |
| `drive_files.py list\|new\|delete FILE.csv` | `list` writes every file on the watch's drive to FILE.csv; `new` lists the files under `Apps/BCKYRD/Activity/` that are not in that list (what a session made); `delete` deletes those, and only those (Edward's agreed exception for test sessions, 8 December 2026). |
| `battery_windows.py DAY.csv A=HH:MM-HH:MM ...` | The battery's draw in each time window, from a battery logger's day log (a CSV, one row every 30 s): the fuel gauge's average current, and the drop in charge. For measurements made unplugged. |
| `sim_race40.txt` | Simulator script: 40 laps of 3 minutes, each finished by R1, lap 41 missed for OUT, end and save (about 2 hours, test build). |

Notes:
- The watch's clock and the PC's agree to a second or two; `watch_race.py` takes screenshots a second apart around each bell so one lands on each short moment.
- Indoors the watch gets no GPS fix, so the tests replay a track at `una_watch`'s default position.
- Another app's alert can cover the screen during a run and take the presses: dismiss it with R1 and run again.
- On firmware 1.8.0-rc1 a script's `hold R1 ...` (the console's `dev button hold`) once reached BCKYRD about 3 s late (8 December 2026), so the hold-to-confirm was cut short. `rc3_session.py` presses, waits and releases instead.
- Stop BCKYRD (`una_watch.py stop BCKYRD`) before the design gallery script, or it starts where the gallery was left.
