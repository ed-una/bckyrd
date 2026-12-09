"""Phase 1's watch test, Race length (test build: 3 minute laps, the 9 minute race).

    py race_length.py OUTDIR STEP

STEP is one of:
  look    open Settings, screenshot Start every and Race length; changes nothing
  set     Start every 60 to 3 min (5 x R1), Race length No limit to 9 min (6 x R1)
  finish  start now, close laps 1, 2 and 3 by R1, wait out the Undo: FINISHED,
          the summary (3 laps, FINISHED), the lap list, Home ("Last: 3 laps")
  out     start now, close laps 1 and 2, miss lap 3: OUT with End race only
          (L1 and L2 do nothing), hold R1 for the summary, Home
  reset   Start every 3 to 60 min (1 x R1), Race length 9 min to No limit (1 x R1)

Run look first: set expects Start every at 60 min and Race length at No limit.
After finish, copy the FIT off with copy_fits.py and check it with
fit_vs_summary.py --laps 5 (3 run laps, 2 rest laps, no rest after lap 3).
Screenshots and the watch log go to OUTDIR. Never writes to the watch's drive.
"""
import math
import os
import sys
import time
from pathlib import Path

sys.path.insert(0, os.path.join(os.environ["UNA_SDK"], "Utilities", "Scripts", "una_watch"))
import una_watch as uw   # noqa: E402

out = Path(sys.argv[1])
step = sys.argv[2]
LAP = 180   # s, the test build's 3 minute laps
out.mkdir(parents=True, exist_ok=True)
log = open(out / "watch.log", "ab")

# A 300 x 200 m loop at 3 m/s, a fix every 5 s, for 30 minutes, at una_watch's
# default position (indoors the watch gets no fix of its own).
LAT0, LON0 = 51.5, -0.1
M_LAT = 1 / 111320.0
M_LON = 1 / (111320.0 * math.cos(math.radians(LAT0)))
corners = [(0, 0), (300, 0), (300, 200), (0, 200)]


def at(d):
    d %= 1000.0
    for i in range(4):
        a, b = corners[i], corners[(i + 1) % 4]
        seg = math.dist(a, b)
        if d <= seg:
            f = d / seg
            return a[0] + (b[0] - a[0]) * f, a[1] + (b[1] - a[1]) * f
        d -= seg
    return corners[0]


track = out / "track.csv"
rows = ["t_s,lat,lon,alt_m,speed_mps"]
for t in range(0, 1800 + 1, 5):
    x, y = at(3.0 * t)
    rows.append(f"{t},{LAT0 + y * M_LAT:.6f},{LON0 + x * M_LON:.6f},20,3.0")
track.write_text("\n".join(rows) + "\n")

w = uw.Watch(None, log.write)
w.open(10.0)
w.require_developer_mode()
w.show_home()
w.cmd("dev log on")
# Just after a restart the app list is empty until the watch has scanned its
# apps (up to about 30 s), so keep trying for a minute.
give_up = time.monotonic() + 60.0
while True:
    try:
        pid = w.launch("BCKYRD")
        break
    except uw.WatchError:
        if time.monotonic() > give_up:
            raise
        w.pump(2.0)
print(f"launched BCKYRD (pid {pid})", flush=True)
w.pump(0.5)


def run(name, lines):
    """Runs a una_watch script; times in ms from its start."""
    p = out / f"{name}.txt"
    p.write_text("\n".join(f"{int(round(t * 1000))}\t{a}" for t, a in sorted(lines, key=lambda s: s[0])) + "\n")
    print(f"{time.strftime('%H:%M:%S')} running {p.name}", flush=True)
    r = uw.Runner(w, out, log)
    r.run(uw.parse_script(str(p)))
    try:
        r.gps_off()
    except uw.WatchError:
        pass


def taps(t, keys, gap=0.6):
    """Clicks each key in turn from time t; returns the time after the last."""
    steps = []
    for k in keys:
        steps.append((t, f"click {k}"))
        t += gap
    return steps, t


def race_start(prefix):
    """Home (Start race selected): New race, Start now. Returns steps and the start time."""
    s = [(0.0, f"gps replay {track}"), (0.0, "hr 150"), (0.5, f"screenshot {prefix}01-home"),
         (0.8, "click R1"), (1.8, f"screenshot {prefix}02-new-race"), (2.0, "click R1")]
    return s, 2.0


if step == "look":
    s, t = taps(2.0, ["L2", "L2", "R1"], 0.7)
    s += [(t + 0.5, "screenshot l01-start-every"), (t + 0.8, "click L2"),
          (t + 1.8, "screenshot l02-race-length"), (t + 2.1, "click R2"),
          (t + 3.0, "screenshot l03-home"), (t + 3.3, "exit")]
    run("look", s)

elif step == "set":
    s, t = taps(2.0, ["L2", "L2", "R1"], 0.7)
    more, t = taps(t + 0.3, ["R1"] * 5, 0.4)
    s += more + [(t + 0.5, "screenshot s01-start-every-3-min"), (t + 0.8, "click L2")]
    more, t = taps(t + 1.6, ["R1"] * 6, 0.4)
    s += more + [(t + 0.5, "screenshot s02-race-length-9-min")]
    more, t = taps(t + 0.8, ["R2", "L1", "L1"], 0.8)
    s += more + [(t + 0.5, "screenshot s03-home"), (t + 0.8, "exit")]
    run("set", s)

elif step == "finish":
    s, S = race_start("f")
    s += [(S + 1.0, "screenshot f03-go"), (S + 6, "screenshot f04-run-lap-1"),
          # Lap 1, then lap 2: closed 20 s in, LAP DONE, REST after the Undo.
          (S + 20, "click R1"), (S + 21, "screenshot f05-lap-1-done"), (S + 32, "screenshot f06-rest-1"),
          (S + LAP + 1, "screenshot f07-go-lap-2"), (S + LAP + 20, "click R1"),
          (S + LAP + 21, "screenshot f08-lap-2-done"), (S + LAP + 32, "screenshot f09-rest-2"),
          (S + 2 * LAP - 6, "screenshot f10-countdown-lap-3"), (S + 2 * LAP + 1, "screenshot f11-go-lap-3"),
          (S + 2 * LAP + 6, "screenshot f12-run-lap-3"),
          # The last lap: LAP 3 DONE with Undo, then FINISHED, then the summary.
          (S + 2 * LAP + 20, "click R1"), (S + 2 * LAP + 21, "screenshot f13-lap-3-done"),
          (S + 2 * LAP + 27, "screenshot f14-lap-3-done-later")]
    E = S + 2 * LAP + 30   # the Undo ends
    s += [(E + 1, "screenshot f15-finished-1"), (E + 2.5, "screenshot f15-finished-2"),
          (E + 4, "screenshot f15-finished-3"), (E + 7, "screenshot f16-summary"),
          (E + 10, "screenshot f17-summary-later"), (E + 10.5, "click L1"),
          (E + 12, "screenshot f18-lap-list"), (E + 12.5, "click R2"),
          (E + 14, "screenshot f19-summary-again"), (E + 14.5, "click R2"),
          (E + 16, "screenshot f20-home"), (E + 16.5, "exit")]
    run("finish", s)

elif step == "out":
    s, S = race_start("o")
    s += [(S + 1.0, "screenshot o03-go"),
          (S + 20, "click R1"), (S + 21, "screenshot o04-lap-1-done"),
          (S + LAP + 20, "click R1"), (S + LAP + 21, "screenshot o05-lap-2-done"),
          (S + 2 * LAP + 6, "screenshot o06-run-lap-3"),
          (S + 3 * LAP - 6, "screenshot o07-countdown-end")]
    B = S + 3 * LAP   # the end bell, lap 3 open
    s += [(B + 1.5, "screenshot o08-out"), (B + 4, "screenshot o09-out-later"),
          (B + 4.5, "click L1"), (B + 5.5, "screenshot o10-after-l1"),
          (B + 6, "click L2"), (B + 7, "screenshot o11-after-l2"),
          (B + 7.5, "click R1"), (B + 8.5, "screenshot o12-after-r1-click"),
          (B + 9, "hold R1 2500"), (B + 9.8, "screenshot o13-holding"),
          (B + 13, "screenshot o14-summary"), (B + 13.5, "click R2"),
          (B + 15, "screenshot o15-home"), (B + 15.5, "exit")]
    run("out", s)

elif step == "reset":
    s, t = taps(2.0, ["L2", "L2", "R1"], 0.7)
    more, t = taps(t + 0.3, ["R1"], 0.4)
    s += more + [(t + 0.5, "screenshot r01-start-every-60-min"), (t + 0.8, "click L2")]
    more, t = taps(t + 1.6, ["R1"], 0.4)
    s += more + [(t + 0.5, "screenshot r02-race-length-no-limit")]
    more, t = taps(t + 0.8, ["R2", "L1", "L1"], 0.8)
    s += more + [(t + 0.5, "screenshot r03-home"), (t + 0.8, "exit")]
    run("reset", s)

else:
    sys.exit(f"unknown step {step}")
w.close()
