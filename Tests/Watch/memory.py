"""Test 7: BCKYRD's memory at its busiest. Starts a race now with a replayed GPS
track and HR, opens THIS LAP and the lap list, and reads the watch's memory
(una_watch mem) on RUN with GPS and HR live; then discards the race.

    py memory.py OUTDIR TRACK.csv

Run it from Home (no race running). Never writes to the watch's drive.
"""
import json
import os
import sys
import time
from pathlib import Path

sys.path.insert(0, os.path.join(os.environ["UNA_SDK"], "Utilities", "Scripts", "una_watch"))
import una_watch as uw   # noqa: E402

out = Path(sys.argv[1])
out.mkdir(parents=True, exist_ok=True)
log = open(out / "watch.log", "ab")
w = uw.Watch(None, log.write)
w.open(10.0)
w.require_developer_mode()
w.show_home()
w.cmd("dev log on")
w.launch("BCKYRD")
w.pump(0.5)

r = uw.Runner(w, out, log)
p = out / "start.txt"
p.write_text(f"""0 gps replay {sys.argv[2]}
0 hr 155
2500 screenshot m01-home
+200 click R1
+1000 click R1
+30000 screenshot m02-run
+300 click L1
+1200 screenshot m03-this-lap
+300 click R2
+1000 screenshot m04-run
""")
r.run(uw.parse_script(str(p)))          # no exit: the replay goes on below
results = []
for i in range(3):
    r.wait_until(time.monotonic() + 5)  # GPS fixes keep coming each second
    m = w.mem()
    results.append(m)
    print(f"--- mem {i + 1} (RUN, GPS replay and HR live)")
    print(uw.format_mem(m))
(out / "mem.json").write_text(json.dumps({"firmware": w.firmware, "readings": results}, indent=2))

p = out / "discard.txt"
p.write_text("""0 click R2
+1000 click L2
+700 click L2
+800 screenshot m05-discard
+300 hold R1 2500
+3500 screenshot m06-home
+300 exit
""")
r2 = uw.Runner(w, out, log)
r2.run(uw.parse_script(str(p)))
try:
    r.gps_off()
except uw.WatchError:
    pass
w.close()
