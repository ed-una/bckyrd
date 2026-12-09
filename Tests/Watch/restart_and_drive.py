"""Step 4, tests 4 and 5 on the watch (test build, 3 minute laps):

  A. Start a race now, finish lap 1, REST.
  B. Restart the watch (the same 'reset' una_watch install uses), relaunch
     BCKYRD: "Race resumed", the right lap, the right time left.
  C. Open the watch's USB drive from the PC, which stops every app as plugging
     into a computer does, across the bell; close it, relaunch: resumed in lap 2.
  D. Finish lap 2, end and save, the summary and the lap list.

    py restart_and_drive.py OUTDIR TRACK.csv [LAP_MIN [RACE_START_EPOCH]]

LAP_MIN is the "Start every" to test with: 3 (the test build, the default) or
15 (the shortest in a release build). The script sets it from 60 min first and
puts it back to 60 min at the end, so start with "Start every" at 60 min.

Screenshots and the watch log go to OUTDIR. Never writes to the watch's drive.
"""
import os
import sys
import time
from pathlib import Path

sys.path.insert(0, os.path.join(os.environ["UNA_SDK"], "Utilities", "Scripts", "una_watch"))
import una_watch as uw   # noqa: E402

out = Path(sys.argv[1])
track = sys.argv[2]
LAP_MIN = int(sys.argv[3]) if len(sys.argv) > 3 else 3
PRESSES = {3: 5, 15: 4}[LAP_MIN]   # R1 presses on "Start every" from 60 min
LAP_SEC = LAP_MIN * 60
# Optional: the race start (epoch seconds, the log's "Race set up: start N") to
# pick up at B when a run stopped after A with the race still going.
RESUME_EPOCH = int(sys.argv[4]) if len(sys.argv) > 4 else 0
out.mkdir(parents=True, exist_ok=True)
log = open(out / "watch.log", "ab")
t_start = time.monotonic()


def note(text):
    line = f"[t45 {time.strftime('%H:%M:%S')} +{time.monotonic() - t_start:6.1f}s] {text}"
    print(line, flush=True)
    log.write((line + "\n").encode())
    log.flush()


w = uw.Watch(None, log.write)
w.open(10.0)
w.require_developer_mode()


def launch():
    w.show_home()
    w.cmd("dev log on")
    # Just after a restart the app list is empty until the watch has scanned
    # its apps (up to about 30 s), so keep trying for a minute.
    give_up = time.monotonic() + 60.0
    while True:
        try:
            pid = w.launch("BCKYRD")
            break
        except uw.WatchError:
            if time.monotonic() > give_up:
                raise
            w.pump(2.0)
    note(f"launched BCKYRD (pid {pid})")
    w.pump(0.5)


def seg(name, text):
    p = out / f"{name}.txt"
    p.write_text(text)
    note(f"segment {name}")
    r = uw.Runner(w, out, log)
    r.run(uw.parse_script(str(p)))
    try:
        r.gps_off()
    except uw.WatchError:
        pass


if RESUME_EPOCH:
    # Pick up at B with a race already running (lap 1 finished, REST).
    race_epoch = RESUME_EPOCH
    note(f"resuming at B, race started at {race_epoch}")
else:
    # Settings: "Start every" from 60 min to LAP_MIN.
    launch()
    seg("settings", "2500 click L2\n+700 click L2\n+700 click R1\n" + "+400 click R1\n" * PRESSES
        + "+800 screenshot s01-start-every\n+300 click R2\n+900 click L1\n+700 click L1\n")
    # A: start now, lap 1 finished at about 25 s, REST.
    race_epoch = time.time() + 6.0   # the race starts about 5 s into segment A
    seg("a", f"""0 gps replay {track}
0 hr 150
500 screenshot a01-home
+200 click R1
+1000 screenshot a02-new-race
+200 click R1
+1200 screenshot a03-go
+5000 screenshot a04-run
+20000 click R1
+1000 screenshot a05-lap-done
+7000 screenshot a06-rest
+500 exit
""")

# B: restart the watch mid-race.
note("restarting the watch")
w.restart()
note("the watch is back")
launch()
seg("b", f"""0 gps replay {track}
0 hr 152
1200 screenshot b01
+1300 screenshot b02-resumed
+1500 screenshot b03
+4000 screenshot b04-race-face
+500 click L1
+1200 screenshot b05-lap-list
+300 click R2
+1000 screenshot b06-race-face
+300 exit
""")

# C: the PC opens the watch's drive (as a computer does), across the bell.
note("opening the watch's USB drive")
drive = uw.open_drive(w)
note(f"drive open at {drive}; the apps are stopped")
time.sleep(max(0.0, race_epoch + LAP_SEC + 30.0 - time.time()))   # past the first bell
note("closing the drive")
uw.close_drive(w, drive)
note("drive closed")
launch()
seg("c", f"""0 gps replay {track}
0 hr 158
1200 screenshot c01
+1300 screenshot c02-resumed
+1500 screenshot c03
+4000 screenshot c04-race-face
+500 click L1
+1200 screenshot c05-this-lap
+300 click L1
+1200 screenshot c06-lap-1
+300 click R2
+1000 screenshot c07-race-face
+300 exit
""")

# D: finish lap 2, end and save.
seg("d", f"""0 gps replay {track}
0 hr 160
10000 click R1
+1000 screenshot d01-lap-2-done
+6000 screenshot d02-rest
+300 click R2
+1000 click L2
+1000 screenshot d03-end-and-save
+300 hold R1 2500
+3500 screenshot d04-summary
+300 click L1
+1500 screenshot d05-lap-list
+300 click L1
+1500 screenshot d06-lap-list-older
+300 click R2
+1200 screenshot d07-home
+300 exit
""")
# "Start every" back to 60 min: one press from 3 (test build) or 15 (release).
# Home shows Start race selected after the summary.
seg("reset", "0 click L2\n+700 click L2\n+700 click R1\n+900 click R1\n"
    "+800 screenshot s02-start-every-60\n+300 click R2\n+300 exit\n")
note("done")
w.close()
