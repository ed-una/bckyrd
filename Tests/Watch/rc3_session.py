"""The rc3 watch session (test build, 3 minute laps), one step at a time.

    py rc3_session.py OUTDIR look       Home and the Settings list, nothing changed
    py rc3_session.py OUTDIR set3       "Start every" from 60 min to 3 min (test)
    py rc3_session.py OUTDIR gpsrests   GPS in rests: On, then back to Off (screenshots)
    py rc3_session.py OUTDIR snap       Start now pressed at :20 and at :45, both discarded
    py rc3_session.py OUTDIR race       the race (about 25 minutes), below
    py rc3_session.py OUTDIR amber      "Charge in this rest" at 35%, two rests, discarded
    py rc3_session.py OUTDIR restart    restart across a bell, OUT, "I'm still in" from RUN
    py rc3_session.py OUTDIR discard    discard a race left running
    py rc3_session.py OUTDIR reset60    "Start every" back to 60 min

Start each step from BCKYRD's Home or the watch face, with no race running
(except discard). The race, laps of 3 minutes from a whole minute T0:
  lap 1  battery 35, not charging: RUN, LAP DONE, then "Charge in this rest"
         (amber) once, REST; the GPS off and on lines in the log.
  lap 2  battery 15: the red "Charge in this rest" once.
  lap 3  on a charger: no prompt; the race stays on screen.
  lap 4  not finished: the watch restarts at 60 s ("reset"), BCKYRD is reopened
         after the bell: Race resumed, then OUT. Keep going, R1 twice; the race
         menu, "I'm still in"; lap 4 NOT TIMED in the lap pages.
  lap 5  finished by R1.
  lap 6  not finished: OUT at the bell. Keep going; R1 at 2 s does nothing,
         R1 at 7 s finishes the unofficial lap. End and save, the summary.

Battery and charging are injected with dev sensor (0x120 level, 0x121
charging: USB connected and charging, unsigned), once the race runs: a value
sent before the app listens never reaches it. GPS is a replayed track.

Learned on 8 December 2026: the console's 'dev button hold' once reached the app
about 3 s late, so holds here are press, wait, release; a screenshot takes up
to 1.5 s, so none goes between presses that must land inside 5 s; another
app's alert can take the screen and the presses. Never writes to the watch's drive.
"""
import math
import os
import sys
import time
from pathlib import Path

sys.path.insert(0, os.path.join(os.environ["UNA_SDK"], "Utilities", "Scripts", "una_watch"))
import una_watch as uw   # noqa: E402

BATTERY_CHARGING = 0x121
LAP = 180

out = Path(sys.argv[1])
what = sys.argv[2]
out.mkdir(parents=True, exist_ok=True)
shots = out / "shots"
shots.mkdir(exist_ok=True)
log = open(out / "watch.log", "ab")
t_start = time.monotonic()


def note(text):
    line = f"[rc3 {time.strftime('%H:%M:%S')} +{time.monotonic() - t_start:7.1f}s] {text}"
    print(line, flush=True)
    log.write((line + "\n").encode())
    log.flush()


# --- the track: a 300 x 200 m loop at 3 m/s, a fix every 5 s, for 2 hours ----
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


rows = ["t_s,lat,lon,alt_m,speed_mps"]
for t in range(0, 7200 + 1, 5):
    x, y = at(3.0 * t)
    rows.append(f"{t},{LAT0 + y * M_LAT:.6f},{LON0 + x * M_LON:.6f},20,3.0")
track = out / "track.csv"
track.write_text("\n".join(rows) + "\n")

w = uw.Watch(None, log.write)
w.open(10.0)
w.require_developer_mode()
runner = uw.Runner(w, out, log)


def launch():
    w.show_home()
    w.cmd("dev log on")
    give_up = time.monotonic() + 90.0
    while True:
        try:
            pid = w.launch("BCKYRD")
            break
        except uw.WatchError:
            if time.monotonic() > give_up:
                raise
            w.pump(2.0)
    note(f"launched BCKYRD (pid {pid})")
    runner.wait_until(time.monotonic() + 2.0)


def seg(name, text):
    """Run script steps with the one runner, so the GPS replay carries on."""
    p = out / f"{name}.txt"
    p.write_text(text)
    note(f"segment {name}")
    runner.run(uw.parse_script(str(p)))


def shot(name):
    (shots / f"{name}.png").write_bytes(uw.png_from_abgr2222(*w.screen()))
    note(f"screenshot {name}")


def click(b):
    w.button(b, "click")
    note(f"click {b}")


def hold_r1(ms):
    """Press, wait, release: the console's 'dev button hold' reached the app
    about 3 s late here, so a hold-to-confirm was cut short."""
    w.button("R1", "press")
    note("R1 down")
    idle(ms / 1000)
    w.button("R1", "release")
    note("R1 up")


def last_screen():
    """The last screen the GUI switched to, from the log ("Screen N.")."""
    log.flush()
    text = (out / "watch.log").read_bytes()[-20000:].decode("utf-8", "replace")
    hits = [ln for ln in text.splitlines() if "switchNow" in ln and "Screen " in ln]
    if not hits:
        return None
    return int(hits[-1].split("Screen ")[1].split(".")[0])


SCREEN_OUT, SCREEN_MENU = 17, 18   # ScreenId in ScreenManager.hpp


def wait_screen(sid, timeout):
    end = time.monotonic() + timeout
    while time.monotonic() < end:
        if last_screen() == sid:
            return True
        idle(0.3)
    note(f"screen {sid} did not come within {timeout} s")
    return False


def open_menu():
    """R2 until the race menu (screen 18) is up: R2 first puts away a moment."""
    for _ in range(3):
        click("R2")
        idle(1.2)
        if last_screen() == 18:
            return
    raise SystemExit("the race menu did not open")


def idle(seconds):
    runner.wait_until(time.monotonic() + seconds)


def until(epoch):
    """Wait (feeding GPS) until the PC's clock reaches epoch."""
    left = epoch - time.time()
    if left > 0:
        runner.wait_until(time.monotonic() + left)


def battery(pct):
    w.sensor(uw.BATTERY_LEVEL, None if pct is None else [float(pct)])
    note(f"battery {pct}")


def charging(state):
    """None: the real state (on USB here); False: not on a charger."""
    if state is None:
        w.sensor(BATTERY_CHARGING, None)
    else:
        w.sensor(BATTERY_CHARGING, [("u", int(state)), ("u", int(state))])
    note(f"charging {state}")


def sensors_on(bpm=150):
    runner.step("gps", ["replay", uw.load_replay(track)])
    runner.step("hr", [str(bpm)])


def settings_open():
    # Home: Start race, Last race, Settings. Settings opens on Start every.
    seg("settings-open", "0 click L2\n+700 click L2\n+700 click R1\n+900 exit\n")


def settings_close():
    # Back to Home, Start race selected.
    seg("settings-close", "0 click R2\n+900 click L1\n+700 click L1\n+700 exit\n")


if what == "look":
    launch()
    shot("a01-home")
    settings_open()
    shot("a02-settings-1")
    for i in range(10):
        click("L2")
        idle(0.6)
        shot(f"a03-settings-{i + 2:02d}")
    for i in range(10):
        click("L1")
        idle(0.3)
    settings_close()
    shot("a04-home")

elif what == "set3":
    launch()
    settings_open()
    for _ in range(5):
        click("R1")
        idle(0.4)
    idle(0.6)
    shot("b01-start-every-3")
    settings_close()

elif what == "reset60":
    launch()
    settings_open()
    click("R1")
    idle(0.8)
    shot("z01-start-every-60")
    settings_close()

elif what == "gpsrests":
    launch()
    settings_open()
    for _ in range(5):
        click("L2")
        idle(0.4)
    idle(0.6)
    shot("c01-gps-in-rests-off")
    click("R1")
    idle(0.8)
    shot("c02-gps-in-rests-on")
    click("R1")
    idle(0.8)
    shot("c03-gps-in-rests-off-again")
    for _ in range(5):
        click("L1")
        idle(0.3)
    settings_close()

elif what == "snap":
    # Start now at :20 (the race starts at :00, 20 s already gone) and at :45
    # (the watch counts down 15 s to the next whole minute). Each is discarded.
    launch()
    sensors_on()
    for sec, tag in ((20, "d1"), (45, "d2")):
        now = time.time()
        target = math.floor(now / 60) * 60 + sec
        if target < now + 8:
            target += 60
        click("R1")                      # Start race: NEW RACE, Start now selected
        idle(1.0)
        shot(f"{tag}-01-new-race")
        until(target - 0.1)
        note(f"Start now pressed at {time.strftime('%H:%M:%S')} ({time.time():.1f})")
        click("R1")
        idle(1.5)
        shot(f"{tag}-02-after-start-now")
        idle(3.0)
        shot(f"{tag}-03")
        # Past the start and GO (any button puts a moment away, R2 included).
        until(math.floor(target / 60 + 0.5) * 60 + 6)
        # Discard: race menu, L2 twice to Discard (Resume, End and save, Discard).
        click("R2")
        idle(1.0)
        click("L2")
        idle(0.5)
        click("L2")
        idle(0.8)
        shot(f"{tag}-04-menu-discard")
        hold_r1(4000)
        idle(2.0)
        shot(f"{tag}-05-after-discard")
        idle(1.0)

elif what == "discard":
    # A race left running: Home or Race resumed, then the race menu.
    launch()
    idle(6.0)
    open_menu()
    click("L2")
    idle(0.5)
    click("L2")
    idle(0.8)
    shot("x01-menu-discard")
    hold_r1(4000)
    idle(2.0)
    shot("x02-after-discard")

elif what == "amber":
    # "Charge in this rest" at 35%, twice (two rests, once in each), then
    # discarded. The battery is injected once the race runs: before that the
    # app is not listening, and a value sent then never reaches it.
    launch()
    sensors_on()
    now = time.time()
    t0 = math.floor(now / 60) * 60 + 60
    if t0 - now < 10:
        t0 += 60
    click("R1")
    idle(1.0)
    until(t0 + 2)
    click("R1")
    note(f"race T0 = {t0}")
    idle(4.0)
    charging(False)
    battery(35)

    def L(n, s):
        return t0 + (n - 1) * LAP + s

    for lap in (1, 2):
        p = f"k{lap}"
        until(L(lap, 10)); shot(f"{p}1-run-battery35")
        until(L(lap, 20)); click("R1"); idle(1.0); shot(f"{p}2-lap-done")
        until(L(lap, 31)); shot(f"{p}3-charge-amber")
        until(L(lap, 36)); shot(f"{p}4-charge-amber-later")
        until(L(lap, 44)); shot(f"{p}5-rest-after-prompt")
        until(L(lap, 110)); shot(f"{p}6-rest-battery35")
        until(L(lap, 165)); shot(f"{p}7-rest-no-second-prompt")
    until(L(3, 8))
    open_menu()
    click("L2")
    idle(0.5)
    click("L2")
    idle(0.8)
    shot("k9-menu-discard")
    hold_r1(4000)
    idle(2.0)
    shot("k9-after-discard")
    runner.step("gps", ["auto"])
    runner.step("hr", ["auto"])
    battery(None)
    charging(None)

elif what == "restart":
    # Restart across a bell, cleanly: lap 1 not finished, the watch restarts at
    # 60 s, BCKYRD reopened after the bell: OUT. Keep going; R1 at 2 s and 3.5 s
    # must do nothing (no screenshot between them: one takes up to 1.5 s).
    # "I'm still in" from RUN: LAP 2 official, lap 1 NOT TIMED. Then discarded.
    launch()
    sensors_on()
    now = time.time()
    t0 = math.floor(now / 60) * 60 + 60
    if t0 - now < 10:
        t0 += 60
    click("R1")
    idle(1.0)
    until(t0 + 2)
    click("R1")
    note(f"race T0 = {t0}")

    def L(n, s):
        return t0 + (n - 1) * LAP + s

    until(L(1, 30)); shot("m01-run-lap1")
    until(L(1, 60))
    note("restarting the watch (reset)")
    w.restart()
    note("the watch is back")
    until(L(2, 8))
    launch()
    sensors_on(155)
    wait_screen(SCREEN_OUT, 25)
    idle(1.0)
    shot("m02-out-lap1")
    keep = time.monotonic()
    click("R1")                          # Keep going
    idle(2.0 - (time.monotonic() - keep))
    click("R1")
    note(f"R1 at {time.monotonic() - keep:.1f} s after Keep going")
    idle(3.5 - (time.monotonic() - keep))
    click("R1")
    note(f"R1 at {time.monotonic() - keep:.1f} s after Keep going")
    idle(4.2 - (time.monotonic() - keep))
    shot("m03-run-unofficial-r1-ignored")
    open_menu()
    shot("m04-race-menu")
    click("L2")
    idle(0.8)
    shot("m05-menu-still-in")
    w.button("R1", "press")
    note("R1 down (I'm still in)")
    idle(0.6)
    shot("m06-still-in-ring")
    idle(3.0)
    w.button("R1", "release")
    note("R1 up")
    idle(1.0)
    shot("m07-after-still-in")
    idle(2.0)
    shot("m08-run-lap2-official")
    click("L1")
    idle(1.2)
    shot("m09-this-lap")
    click("L1")
    idle(1.2)
    shot("m10-lap1-not-timed")
    click("R2")
    idle(1.2)
    shot("m11-back-to-race")
    open_menu()
    click("L2")
    idle(0.5)
    click("L2")
    idle(0.8)
    shot("m12-menu-discard")
    hold_r1(4000)
    idle(2.0)
    shot("m13-after-discard")
    runner.step("gps", ["auto"])
    runner.step("hr", ["auto"])

elif what == "race":
    launch()
    sensors_on()
    # Start now just after a whole minute: T0 is that minute.
    now = time.time()
    t0 = math.floor(now / 60) * 60 + 60
    if t0 - now < 10:
        t0 += 60
    click("R1")
    idle(1.0)
    shot("e01-new-race")
    until(t0 + 2)
    click("R1")                          # Start now, 2 s after T0: snaps back to T0
    note(f"race T0 = {t0}")
    idle(4.0)
    # Once the race runs: before that the app is not listening, and a value
    # sent then never reaches it (the 8 December run lost lap 1's 35% so).
    charging(False)
    battery(35)
    shot("e02-run-lap1-go")

    def L(n, s):
        """Epoch time s seconds into lap n."""
        return t0 + (n - 1) * LAP + s

    # Lap 1: battery 35, not charging.
    until(L(1, 10)); shot("e03-run-lap1-battery35")
    until(L(1, 20)); click("R1"); idle(1.0); shot("e04-lap1-done")
    until(L(1, 31)); shot("e05-charge-amber-1")
    until(L(1, 35)); shot("e06-charge-amber-2")
    until(L(1, 44)); shot("e07-rest-after-prompt")
    until(L(1, 70)); shot("e08-rest-lap1-battery35")
    until(L(1, 125)); shot("e09-one-min")
    until(L(1, 150)); shot("e10-rest-no-second-prompt")
    # Lap 2: battery 15, not charging.
    battery(15)
    until(L(2, 8)); shot("f01-run-lap2-battery15")
    until(L(2, 20)); click("R1"); idle(1.0); shot("f02-lap2-done")
    until(L(2, 31)); shot("f03-charge-red-1")
    until(L(2, 35)); shot("f04-charge-red-2")
    until(L(2, 44)); shot("f05-rest-after-prompt")
    until(L(2, 100)); shot("f06-rest-lap2-battery15")
    until(L(2, 165)); shot("f07-rest-no-second-prompt")
    # Lap 3: on a charger (it is: the PC's USB, but the sensor only reports
    # a change, so it is injected): no prompt, and the race stays on screen.
    charging(True)
    until(L(3, 8)); shot("g01-run-lap3-charging")
    until(L(3, 20)); click("R1"); idle(1.0); shot("g02-lap3-done")
    until(L(3, 33)); shot("g03-rest-charging-no-prompt")
    until(L(3, 90)); shot("g04-rest-charging")
    # Lap 4: not finished; the watch restarts at 60 s, BCKYRD is reopened after the bell.
    battery(None)
    until(L(4, 10)); shot("h01-run-lap4")
    until(L(4, 60))
    note("restarting the watch (reset)")
    w.restart()
    note("the watch is back")
    until(L(5, 8))
    launch()
    sensors_on(155)
    idle(0.5)
    shot("h02-reopened")
    idle(2.0)
    shot("h03-reopened-2")
    wait_screen(SCREEN_OUT, 25)
    idle(1.0)
    shot("h04-out")
    click("R1")                          # Keep going
    keep = time.monotonic()
    idle(2.0 - (time.monotonic() - keep))
    click("R1")                          # 2 s after: ignored
    idle(0.8)
    shot("h05-r1-at-2s-ignored")
    idle(4.0 - (time.monotonic() - keep))
    click("R1")                          # 4 s after: ignored
    idle(0.8)
    shot("h06-r1-at-4s-ignored")
    open_menu()
    shot("h07-race-menu-out")
    click("L2")
    idle(0.8)
    shot("h08-menu-still-in")
    w.button("R1", "press")
    note("R1 down (I'm still in)")
    idle(1.4)
    shot("h09-still-in-hold")
    idle(2.6)
    w.button("R1", "release")
    note("R1 up")
    idle(1.0)
    shot("h10-after-still-in")
    idle(2.0)
    shot("h11-run-lap5")
    click("L1")
    idle(1.2)
    shot("h12-this-lap")
    click("L1")
    idle(1.2)
    shot("h13-lap4-not-timed")
    click("L1")
    idle(1.2)
    shot("h14-lap3")
    click("R2")
    idle(1.2)
    shot("h15-back-to-race")
    # Lap 5: finished by R1.
    until(L(5, 90)); click("R1"); idle(1.0); shot("i01-lap5-done")
    # Lap 6: not finished: OUT at the bell.
    until(L(6, 30)); shot("j01-run-lap6")
    until(L(7, 0))
    wait_screen(SCREEN_OUT, 15)
    idle(1.0)
    shot("j02-out-lap6")
    idle(1.0)
    click("R1")                          # Keep going
    keep = time.monotonic()
    idle(2.0 - (time.monotonic() - keep))
    click("R1")
    idle(0.8)
    shot("j03-r1-at-2s-ignored")
    idle(7.0 - (time.monotonic() - keep))
    click("R1")                          # 7 s after: counts
    idle(1.0)
    shot("j04-r1-at-7s-counts")
    idle(12.0)
    shot("j05-rest-unofficial")
    open_menu()
    click("L2")
    idle(0.5)
    click("L2")
    idle(0.8)
    shot("j06-menu-end-and-save")
    hold_r1(4000)
    idle(3.0)
    shot("j07-after-end")
    idle(3.0)
    shot("j08-summary")
    click("L1")
    idle(1.5)
    shot("j09-lap-list")
    for i in range(6):
        click("L1")
        idle(1.2)
        shot(f"j10-lap-list-{i + 1}")
    click("R2")
    idle(1.5)
    shot("j11-home")
    runner.step("gps", ["auto"])
    runner.step("hr", ["auto"])
    battery(None)
    charging(None)

else:
    raise SystemExit("look, set3, gpsrests, snap, discard, amber, race or reset60")

note("done")
w.close()
