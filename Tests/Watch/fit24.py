"""Test 3, sized for a 24 hour race: how long does saving the FIT file take?

Needs the FIT size build installed, "Start every" at 60 min,
and BCKYRD not running a race. Each case starts a race now; the measurement
build fills the FIT file with 86400 records and 48 laps (about 90 s); then:

 case 1, in-app:  R2, End and save, hold R1. The log's "FIT file saved in N ms".
 case 2, kernel:  the PC opens the watch's drive (as copy_fits.py does), so the
                  kernel stops BCKYRD with that file open. Timed from
                  "usb drive on" to the drive appearing; the watch's own log
                  file is read off the drive for "FIT file saved in N ms".

Then copies the newest FIT files off (never writes to the drive), closes the
drive, reopens BCKYRD (restarting the watch if it will not open) and discards
case 2's race.

    py fit24.py OUTDIR
"""
import os
import re
import shutil
import sys
import time
from pathlib import Path

sys.path.insert(0, os.path.join(os.environ["UNA_SDK"], "Utilities", "Scripts", "una_watch"))
import una_watch as uw   # noqa: E402

out = Path(sys.argv[1])
out.mkdir(parents=True, exist_ok=True)
logf = open(out / "watch.log", "ab")
recent = bytearray()


def sink(data):
    logf.write(data)
    logf.flush()
    recent.extend(data)


def note(text):
    line = f"[fit24 {time.strftime('%H:%M:%S')}] {text}"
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


def text():
    return recent.decode("utf-8", "replace")


def start_and_fill(case, fill=True):
    recent.clear()
    note(f"{case}: start a race now")
    launch()
    w.pump(0.5)
    run(f"{case}-start", "0 hr 150\n2500 screenshot " + case + "-a-home\n+200 click R1\n+1000 click R1\n"
                         "+5000 screenshot " + case + "-b-run\n+300 exit\n")
    if fill:
        wait_fill(case)


w = uw.Watch(None, sink)
w.open(10.0)
w.require_developer_mode()
w.show_home()
w.cmd("dev log on")

def wait_fill(case):
    give_up = time.monotonic() + 300
    while not re.search(r"FIT size test: 86400 extra", text()):
        if time.monotonic() > give_up:
            raise SystemExit(f"{case}: the fill never reached 86400 records")
        w.pump(5.0)
        g = re.findall(r"FIT size test: (\d+) extra", text())
        if g:
            note(f"{case}: {g[-1]} records")
    note(f"{case}: 86400 records and 48 laps in the file")
    w.pump(3.0)
    shot(f"{case}-c-full")


if len(sys.argv) > 2 and sys.argv[2] == "case2":
    # A race is already running. The fill counter is the service's own, so it
    # fills once a session: stop BCKYRD and reopen it (Race resumed, a new FIT file).
    recent.clear()
    note("case2: stop BCKYRD and reopen it, so the new FIT file fills")
    w.stop("BCKYRD")
    w.pump(3.0)
    launch()
    w.pump(1.0)
    wait_fill("case2")
else:
    # Case 1: End and save from the race menu.
    start_and_fill("case1")
    recent.clear()
    note("case1: R2, End and save, hold R1")
    run("case1-end", "0 click R2\n+1000 click L2\n+800 screenshot case1-d-menu\n+300 hold R1 2500\n"
                     "+6000 screenshot case1-e-summary\n+300 exit\n")
    w.pump(5.0)
    g = re.findall(r"FIT file saved in (\d+) ms", text())
    note(f"case1: FIT file saved in {g[-1] if g else '?'} ms (log)")
    shot("case1-f-after")
    w.pump(2.0)
    run("case1-home", "0 click R2\n+1500 screenshot case1-g-home\n+300 exit\n")
    # Case 2 starts a race in a new session (the fill runs once a session).
    start_and_fill("case2_race", fill=False)
    recent.clear()
    note("case2: stop BCKYRD and reopen it, so the new FIT file fills")
    w.stop("BCKYRD")
    w.pump(3.0)
    launch()
    w.pump(1.0)
    wait_fill("case2")

# Case 2: the kernel stops BCKYRD with the full file open.
recent.clear()
note("case2: open the watch's drive (the kernel stops every app)")
t0 = time.monotonic()
drive = uw.open_drive(w)
t_drive = time.monotonic() - t0
note(f"case2: drive at {drive} after {t_drive:.1f} s (usb drive on to drive found)")
try:
    g = re.findall(r"FIT file saved in (\d+) ms", text())
    note(f"case2: serial log says: FIT file saved in {g[-1] if g else '?'} ms")
    # The watch's own log files.
    logs = sorted([p for p in Path(drive).rglob("*.log")] + [p for p in Path(drive).rglob("*.txt")
                   if "log" in p.name.lower()], key=lambda p: p.stat().st_mtime, reverse=True)
    for p in logs[:6]:
        dst = out / ("drive__" + str(p.relative_to(drive)).replace(os.sep, "__"))
        shutil.copyfile(p, dst)
        body = dst.read_text("utf-8", "replace")
        for line in body.splitlines():
            if "FIT file saved" in line or "FIT file save failed" in line or "BCKYRD" in line and "kill" in line.lower():
                note(f"case2: {p.name}: {line.strip()}")
    fits = sorted(Path(drive).rglob("*.fit"), key=lambda p: p.stat().st_mtime, reverse=True)
    for p in fits[:4]:
        dst = out / str(p.relative_to(drive)).replace(os.sep, "__")
        shutil.copyfile(p, dst)
        note(f"copied {p.relative_to(drive)} ({p.stat().st_size} bytes)")
finally:
    uw.close_drive(w, drive)
    note("case2: drive closed")

w.show_home()
w.cmd("dev log on")
recent.clear()
launch()
w.pump(9.0)
shot("case2-d-reopen")
if "no room for a" in text() or "AppStart failed" in text():
    note("case2: BCKYRD would not open (memory): restarting the watch")
    w.restart()
    w.show_home()
    w.cmd("dev log on")
    launch()
    w.pump(9.0)
    shot("case2-d-reopen-after-restart")
# Race resumed has gone by now (it lasts 5 s): no R1 here, it would finish the lap. Discard (race menu, Discard, hold R1).
run("case2-discard", "0 click R2\n+1000 click L2\n+700 click L2\n"
                     "+800 screenshot case2-e-discard\n+300 hold R1 2500\n+3500 screenshot case2-f-home\n+300 exit\n")
w.close()
