"""Leave BCKYRD mid-race and reopen it, again and again: does the watch ever
say "Not enough memory to start this app"?

Starts a race now (with "Start every" at 60 min the whole test is lap 1).
Then:
 - for each wait in WAITS: stops BCKYRD (its service and screens close and the
   watch face comes back, as after any exit), waits, reads the watch's memory,
   opens BCKYRD again;
 - twice: opens the watch's drive from the PC (as copy_fits.py does), closes
   it, reads the memory and opens BCKYRD again at once. If that fails, restarts
   the watch and opens BCKYRD once more.
After each open it reads the watch log for the kernel's "no room for a ...
byte image" line (with the largest free piece) and for "Race resumed", and
takes screenshots. Discards the race at the end. The table goes to
OUTDIR\\results.csv.

    py leave_reopen.py OUTDIR

Run it from BCKYRD's Home or the watch face, with no race running and "Start
every" at 60 min. Never writes to the watch's drive.
"""
import csv
import os
import re
import sys
import time
from pathlib import Path

sys.path.insert(0, os.path.join(os.environ["UNA_SDK"], "Utilities", "Scripts", "una_watch"))
import una_watch as uw   # noqa: E402

WAITS = [5, 30, 60, 120, 180]   # seconds on the watch face before each reopen
DRIVE_CYCLES = 2

out = Path(sys.argv[1])
out.mkdir(parents=True, exist_ok=True)
logf = open(out / "watch.log", "ab")
recent = bytearray()
everything = bytearray()
rows = []


def sink(data):
    logf.write(data)
    logf.flush()
    recent.extend(data)
    everything.extend(data)


def note(text):
    line = f"[lr {time.strftime('%H:%M:%S')}] {text}"
    print(line, flush=True)
    sink((line + "\n").encode())


def shot(name):
    try:
        (out / f"{name}.png").write_bytes(uw.png_from_abgr2222(*w.screen()))
    except uw.WatchError as e:
        note(f"no screenshot {name}: {e}")


def launch():
    give_up = time.monotonic() + 60.0
    while True:
        try:
            return w.launch("BCKYRD")
        except uw.WatchError:
            if time.monotonic() > give_up:
                raise
            w.pump(2.0)


def run(name, text):
    p = out / f"{name}.txt"
    p.write_text(text)
    uw.Runner(w, out, logf).run(uw.parse_script(str(p)))


def heap():
    """Total free and how it is split, from 'dev mem', just before a reopen."""
    try:
        m = w.mem()
    except uw.WatchError as e:
        note(f"no memory reading: {e}")
        return {}
    s, d = m.get("sys_heap", {}), m.get("sys_heap_detail", {})
    h = {"free": s.get("free"), "total": s.get("total"),
         "top": d.get("sbrk_headroom"), "inside": d.get("fordblks"),
         "pieces": d.get("ordblks"), "images": d.get("images")}
    note(f"memory: {h['free']} B free of {h['total']}; {h['top']} B never handed out (one piece "
         f"at the top), {h['inside']} B free inside in {h['pieces']} pieces; app images {h['images']} B")
    return h


def race_start():
    m = re.findall(r"Race set up: start (\d+)", everything.decode("utf-8", "replace"))
    return int(m[-1]) if m else None


def reopen(case, wait, h):
    """Open BCKYRD, then record whether it opened, resumed, and the lap and time left due."""
    recent.clear()
    note(f"{case}: reopen BCKYRD")
    launch()
    t_open = time.time()
    w.pump(3.5)
    shot(f"{case}-b1")
    w.pump(5.0)
    shot(f"{case}-b2")
    text = recent.decode("utf-8", "replace")
    ok = not ("no room for a" in text or "AppStart failed" in text)
    largest = ""
    lap = ""
    if not ok:
        for line in text.splitlines():
            if "ImageHeap" in line or "AppStart failed" in line:
                note(f"{case}: {line.strip()}")
            g = re.search(r"largest free is (\d+)", line)
            if g:
                largest = g.group(1)
        note(f"{case}: NOT ENOUGH MEMORY")
    g = re.search(r"Race resumed, lap (\d+)", text)
    if g:
        lap = g.group(1)
    start = race_start()
    due = ""
    if start:
        el = int(t_open + 3.5 - start)
        due = f"lap {el // 3600 + 1}, {(3600 - el % 3600) // 60}:{(3600 - el % 3600) % 60:02d} left at b1"
    note(f"{case}: " + ("opened" if ok else "FAILED") + (f", race resumed, lap {lap}" if lap else ", no Race resumed")
         + (f"; due {due}" if due else ""))
    rows.append({"case": case, "wait_s": wait, "opened": "yes" if ok else "NOT ENOUGH MEMORY",
                 "resumed_lap": lap, "due": due, "largest_free_on_failure": largest,
                 "free": h.get("free"), "top_piece": h.get("top"), "free_inside": h.get("inside"),
                 "pieces": h.get("pieces"), "images": h.get("images")})
    return ok


w = uw.Watch(None, sink)
w.open(10.0)
w.require_developer_mode()
w.show_home()
w.cmd("dev log on")

note("start a race now")
launch()
w.pump(0.5)
run("start", "0 hr 150\n2500 screenshot r00-home\n+200 click R1\n+1000 click R1\n"
             "+8000 screenshot r01-run\n+300 exit\n")

last_ok = True
for i, wait in enumerate(WAITS, 1):
    case = f"leave{i}"
    note(f"{case}: leave BCKYRD")
    w.stop("BCKYRD")
    w.pump(3.0)
    shot(f"{case}-a-watch-face")
    note(f"{case}: {wait} s on the watch face")
    w.pump(float(wait))
    last_ok = reopen(case, wait, heap())
    w.pump(5.0)

for i in range(1, DRIVE_CYCLES + 1):
    case = f"drive{i}"
    note(f"{case}: open the watch's drive (every app stops)")
    drive = uw.open_drive(w)
    note(f"{case}: drive open at {drive}")
    time.sleep(5.0)
    uw.close_drive(w, drive)
    note(f"{case}: drive closed")
    w.show_home()
    w.cmd("dev log on")
    last_ok = reopen(case, 0, heap())
    if not last_ok:
        note(f"{case}: restarting the watch")
        w.restart()
        w.show_home()
        w.cmd("dev log on")
        last_ok = reopen(f"{case}-after-restart", 0, heap())
    w.pump(5.0)

failed = sum(1 for r in rows if r["opened"] != "yes")
note(f"{failed} of {len(rows)} opens failed")
with open(out / "results.csv", "w", newline="") as f:
    wr = csv.DictWriter(f, fieldnames=list(rows[0].keys()))
    wr.writeheader()
    wr.writerows(rows)
for r in rows:
    print(r)

if last_ok:
    # Discard the race: race menu, Discard, hold R1. (If the last open failed,
    # BCKYRD is not on screen: restart the watch and discard by hand.)
    run("discard", "0 click R2\n+1000 click L2\n+700 click L2\n+800 screenshot r02-discard\n"
                   "+300 hold R1 2500\n+3500 screenshot r03-home\n+300 exit\n")
w.close()
