"""Check a BCKYRD FIT file with fitparse (an independent reader):

    py fit_vs_summary.py FILE.fit [--sec N] [--m N] [--laps N]

Lists the laps, then checks: the laps run back to back with no gap or
overlap; the laps' times and distances add up to the session's; and, when
given, the session's time (s), distance (m, within 10 m, as the summary
rounds to 10 m) and lap count match what the summary screen showed.
"""
import argparse
import sys

from fitparse import FitFile

ap = argparse.ArgumentParser()
ap.add_argument("fit")
ap.add_argument("--sec", type=float)
ap.add_argument("--m", type=float)
ap.add_argument("--laps", type=int)
a = ap.parse_args()

f = FitFile(a.fit, check_crc=True)
laps = [m.get_values() for m in f.get_messages("lap")]
sessions = [m.get_values() for m in f.get_messages("session")]
records = list(f.get_messages("record"))
problems = []

print(f"{a.fit}\n  {len(records)} records, {len(laps)} laps, {len(sessions)} session(s); CRC checked")
for i, l in enumerate(laps):
    print(f"  lap {i}: {l['start_time']:%H:%M:%S} to {l['timestamp']:%H:%M:%S}  "
          f"{l['total_elapsed_time']:7.1f} s  {(l.get('total_distance') or 0):7.1f} m  "
          f"HR {l.get('avg_heart_rate')}  {l.get('intensity')}  {l.get('lap_trigger')}")
for prev, cur in zip(laps, laps[1:]):
    if cur["start_time"] != prev["timestamp"]:
        problems.append(f"gap or overlap: a lap ends {prev['timestamp']}, the next starts {cur['start_time']}")
    if abs((prev["timestamp"] - prev["start_time"]).total_seconds() - prev["total_elapsed_time"]) > 1:
        problems.append(f"lap ending {prev['timestamp']}: elapsed time does not match its start and end")

if len(sessions) != 1:
    problems.append(f"{len(sessions)} sessions")
else:
    s = sessions[0]
    lap_sec = sum(l["total_elapsed_time"] for l in laps)
    lap_m = sum((l.get("total_distance") or 0) for l in laps)
    print(f"  session: {s['start_time']:%H:%M:%S}, {s['total_elapsed_time']:.1f} s, "
          f"{(s.get('total_distance') or 0):.1f} m, {s.get('num_laps')} laps, avg HR {s.get('avg_heart_rate')}")
    print(f"  laps add up to {lap_sec:.1f} s and {lap_m:.1f} m")
    if abs(lap_sec - s["total_elapsed_time"]) > 1:
        problems.append(f"laps' time {lap_sec} s != session {s['total_elapsed_time']} s")
    if abs(lap_m - (s.get("total_distance") or 0)) > 2:
        problems.append(f"laps' distance {lap_m} m != session {s.get('total_distance')} m")
    if s.get("num_laps") != len(laps):
        problems.append(f"session num_laps {s.get('num_laps')} != {len(laps)} lap messages")
    if laps and laps[0]["start_time"] != s["start_time"]:
        problems.append("the first lap does not start with the session")
    if a.sec is not None and abs(s["total_elapsed_time"] - a.sec) > 1:
        problems.append(f"session time {s['total_elapsed_time']} s != summary {a.sec} s")
    if a.m is not None and abs((s.get("total_distance") or 0) - a.m) > 10:
        problems.append(f"session distance {s.get('total_distance')} m != summary {a.m} m")
if a.laps is not None and len(laps) != a.laps:
    problems.append(f"{len(laps)} laps, expected {a.laps}")

print("  OK" if not problems else "  PROBLEMS:\n    " + "\n    ".join(problems))
sys.exit(1 if problems else 0)
