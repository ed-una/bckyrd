"""The step 3 watch test: build a replay track and a script for a timed start about
six minutes ahead, then run it on the watch with una_watch run.

    py watch_race.py OUTDIR [--dry]

Times in the script are from launch. The bells are worked out from the PC clock,
which matches the watch's to the minute; screenshots around each bell are taken
a second apart so that one of them lands on each short moment.
"""
import datetime as dt
import math
import os
import subprocess
import sys
from pathlib import Path

out = Path(sys.argv[1])
dry = "--dry" in sys.argv
out.mkdir(parents=True, exist_ok=True)

LAUNCH_DELAY = 4.0      # s from now to the script's time 0 (home, launch, 2 s pump)
LAP = 180               # s, the test build's 3 minute laps

# --- the track: a 300 x 200 m loop at 3 m/s, a fix every 5 s, for 30 min --------
LAT0, LON0 = 51.5, -0.1         # una_watch's own default fix (no real fix indoors)
M_LAT = 1 / 111320.0
M_LON = 1 / (111320.0 * math.cos(math.radians(LAT0)))
SPEED = 3.0
corners = [(0, 0), (300, 0), (300, 200), (0, 200)]
perim = 1000.0


def at(d):
    d %= perim
    for i in range(4):
        a, b = corners[i], corners[(i + 1) % 4]
        seg = math.dist(a, b)
        if d <= seg:
            f = d / seg
            return a[0] + (b[0] - a[0]) * f, a[1] + (b[1] - a[1]) * f
        d -= seg
    return corners[0]


rows = ["t_s,lat,lon,alt_m,speed_mps"]
for t in range(0, 1800 + 1, 5):
    x, y = at(SPEED * t)
    rows.append(f"{t},{LAT0 + y * M_LAT:.6f},{LON0 + x * M_LON:.6f},20,{SPEED}")
(out / "track.csv").write_text("\n".join(rows) + "\n")

# --- when to start -----------------------------------------------------------
now = dt.datetime.now()
t_launch = now + dt.timedelta(seconds=LAUNCH_DELAY)
earliest = now + dt.timedelta(minutes=7)
start = earliest.replace(second=0, microsecond=0)
while start.minute % 5 or start < earliest:
    start += dt.timedelta(minutes=1)
next_hour = (now.replace(minute=0, second=0, microsecond=0) + dt.timedelta(hours=1))
diff = int(((start - next_hour).total_seconds() // 60) % 1440)
picker = ["click L1"] * (diff // 5) if diff <= 720 else ["click L2"] * ((1440 - diff) // 5)
B0 = (start - t_launch).total_seconds()

steps = []          # (absolute seconds from launch, action)


def add(t, action):
    steps.append((t, action))


def burst(t0, name, n, gap=1.0):
    for i in range(n):
        add(t0 + i * gap, f"screenshot {name}-{i + 1}")


# Settings: Start every 3 min (Home: L2 L2 R1; R1 x5 from 60).
add(0.0, f"gps replay {out / 'track.csv'}")
add(0.0, "hr 148")
add(2.5, "screenshot 01-home")
t = 2.7
for a in ["click L2", "click L2", "click R1"]:
    add(t, a); t += 0.7
add(t + 0.3, "screenshot 02-settings"); t += 0.5
for _ in range(5):
    add(t, "click R1"); t += 0.35
add(t + 0.5, "screenshot 03-settings-3-min"); t += 0.7
# Home, Start race, New race: Pick a time.
for a in ["click R2", "click L1", "click L1", "click R1"]:
    add(t, a); t += 0.8
# New race must never time out: wait 40 s on it (the idle limit elsewhere is 30 s).
add(t + 40.0, "screenshot 04a-new-race-after-40-s"); t += 40.3
add(t, "click L2"); t += 0.7
add(t, "click L2"); t += 0.7
add(t, "screenshot 04-new-race-pick"); t += 0.3
add(t, "click R1"); t += 1.0
for a in picker:
    add(t, a); t += 0.4
add(t + 0.4, "screenshot 05-start-time"); t += 0.6
add(t, "click R1"); t += 1.2
add(t, "screenshot 06-waiting")
nav_end = t

# Before the start: 5 min, 1 min, the countdown, GO.
burst(B0 - 300 + 2, "07-five-min", 3)
burst(B0 - 60 + 2, "08-one-min-before-start", 2)
burst(B0 - 8, "09-countdown-start", 3, 2.0)
burst(B0 + 0.3, "10-go-lap-1", 3)
# Lap 1: RUN, THIS LAP, finish and undo, finish, REST, the lap list.
add(B0 + 6, "screenshot 11-run")
add(B0 + 7, "click L1")
add(B0 + 8, "screenshot 12-this-lap")
add(B0 + 8.5, "click L2")
add(B0 + 9.5, "screenshot 13-back-to-run")
add(B0 + 13, "click R1")
add(B0 + 14, "screenshot 14-lap-done")
add(B0 + 14.5, "click R1")
add(B0 + 15.5, "screenshot 15-undone-run")
add(B0 + 20, "click R1")
add(B0 + 21, "screenshot 16-lap-done-again")
add(B0 + 27.5, "screenshot 17-rest")
add(B0 + 28, "click L1")
add(B0 + 29.5, "screenshot 18-lap-list-in-rest")
add(B0 + 30, "click R2")
add(B0 + 31, "screenshot 19-rest-again")
add(B0 + 60, "hr 121")
# Bell 1 (lap 2): 1 min warning in REST, countdown, GO.
B1 = B0 + LAP
burst(B1 - 60 + 2, "20-one-min-rest", 2)
burst(B1 - 8, "21-countdown-lap-2", 3, 2.0)
burst(B1 + 0.3, "22-go-lap-2", 3)
add(B1 + 1, "hr 156")
add(B1 + 20, "click R1")
add(B1 + 21, "screenshot 23-lap-2-done")
add(B1 + 28, "screenshot 24-rest-lap-2")
# Bell 2 (lap 3): not finished.
B2 = B1 + LAP
burst(B2 + 0.3, "25-go-lap-3", 3)
add(B2 + 10, "screenshot 26-run-lap-3")
add(B2 + 30, "hr 163")
burst(B2 + 120 + 2, "27-one-min-run", 2)
burst(B2 + 180 - 8, "28-countdown-run", 3, 2.0)
# Bell 3: OUT. Keep going, then end and save.
B3 = B2 + LAP
burst(B3 + 1, "29-out", 2)
add(B3 + 4, "click L2")
add(B3 + 5, "screenshot 30-out-end-race")
add(B3 + 5.5, "click L1")
add(B3 + 6.5, "click R1")
add(B3 + 8, "screenshot 31-unofficial-run")
add(B3 + 20, "screenshot 32-unofficial-run-later")
add(B3 + 21, "click R2")
add(B3 + 22, "screenshot 33-race-menu")
add(B3 + 22.5, "click L2")
add(B3 + 23.5, "screenshot 34-end-and-save")
add(B3 + 24, "hold R1 600")
add(B3 + 24.4, "screenshot 35-hold-let-go")
add(B3 + 26, "screenshot 36-menu-after-let-go")
add(B3 + 27, "hold R1 2500")
add(B3 + 27.8, "screenshot 37-holding")
add(B3 + 31, "screenshot 38-summary")
add(B3 + 31.5, "click L1")
add(B3 + 33, "screenshot 39-lap-list-after")
add(B3 + 33.5, "click L1")
add(B3 + 35, "screenshot 40-lap-list-older")
add(B3 + 35.5, "click R2")
add(B3 + 36.5, "click R2")
add(B3 + 38, "screenshot 41-home-after")
add(B3 + 39, "exit")

steps.sort(key=lambda s: s[0])
lines = [f"# Watch test, start {start:%H:%M} (bell 0 at {B0:.1f} s from launch)"]
lines += [f"{int(round(t * 1000))}\t{a}" for t, a in steps]
(out / "race.txt").write_text("\n".join(lines) + "\n")
print(f"now {now:%H:%M:%S}, start {start:%H:%M}, picker {len(picker)} x {picker[0] if picker else '-'}, "
      f"navigation ends {nav_end:.1f} s, bell 0 at {B0:.1f} s, run {(B3 + 39) / 60:.1f} min")
if B0 - 300 < nav_end + 5:
    sys.exit("too close: the 5 min warning would come during navigation")
if dry:
    sys.exit(0)
tool = Path(os.environ["UNA_SDK"]) / "Utilities" / "Scripts" / "una_watch" / "una_watch.py"
sys.exit(subprocess.call([sys.executable, str(tool), "run", str(out / "race.txt"),
                          "--out", str(out / "shots"), "--launch", "BCKYRD"]))
