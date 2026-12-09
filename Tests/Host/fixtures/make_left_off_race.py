#!/usr/bin/env python3
"""Write left-off-race.bin: a made-up race file, as BCKYRD 1.0.0-rc1 left it.

Every number here is invented. The story is one that happened in a real
race: the watch went flat in lap 13, so the runner was OUT at its bell; the
runner carried on (laps 14 to 23 unofficial, lap 14 finished soon after the
watch came back on, with no distance); then the watch went flat again in
lap 24 and the race was never ended. LeftOffRace_test.cpp reads the file
with today's code.

The file is written in rc1's format (version 1): the same record layout as
today (RaceRecord.hpp), with a header that says version 1, so the test also
proves that a file from rc1 still reads.

    py make_left_off_race.py        (writes left-off-race.bin next to this file
                                     and prints the values the test checks)
"""
import calendar
import os
import struct
import zlib

HERE = os.path.dirname(os.path.abspath(__file__))

YARD = 3600
LOOP_M = 6706
START = calendar.timegm((2027, 1, 2, 9, 0, 0))       # Saturday 2 January 2027, 09:00:00 UTC
FLAT_AGAIN = START + 23 * YARD + 1415                  # in lap 24, 23:23:35 into the race

# Laps 1 to 12: finished and official. (run s, metres, average HR)
OFFICIAL = [(3010, 6731, 132), (3045, 6722, 134), (3102, 6745, 135), (3080, 6718, 136),
            (3150, 6760, 138), (3205, 6739, 139), (3190, 6727, 139), (3260, 6751, 141),
            (3315, 6744, 142), (3290, 6733, 142), (3380, 6758, 143), (3420, 6741, 144)]
# Lap 13: open when the watch went flat 40 minutes in, so OUT at its bell.
LAP13 = (YARD, 5512, 141)
# Laps 14 to 23: unofficial, finished. Lap 14 was finished 8:12 in, just after
# the watch came back on, and the distance before that was lost.
UNOFFICIAL = [(492, 0, 150), (3330, 6722, 137), (3365, 6748, 136), (3401, 6730, 135),
              (3388, 6741, 135), (3452, 6755, 134), (3476, 6729, 133), (3498, 6760, 133),
              (3510, 6738, 132), (3525, 6747, 131)]
LAP24_M = 1688            # lap 24 so far, when the watch went flat again
REST_WANDER_M = 14820     # rc1 counted GPS metres in the rests too

CLOSED, OFFICIAL_FLAG = 1, 2


def lap(run, dist, hr, flags):
    return struct.pack("<IIIHBB", run, YARD - run if flags & CLOSED else 0, dist, hr, flags, 0)


def main():
    laps = [lap(r, d, h, CLOSED | OFFICIAL_FLAG) for r, d, h in OFFICIAL]
    laps.append(lap(*LAP13, OFFICIAL_FLAG))
    laps += [lap(r, d, h, CLOSED) for r, d, h in UNOFFICIAL]

    laps_m = sum(d for _, d, _ in OFFICIAL) + LAP13[1] + sum(d for _, d, _ in UNOFFICIAL)
    race_m = laps_m + REST_WANDER_M + LAP24_M
    hr_count = FLAT_AGAIN - START - 2 * 900   # about 15 minutes off each time
    hr_sum = hr_count * 137
    run_sum = sum(r for r, _, _ in OFFICIAL)
    best = min(r for r, _, _ in OFFICIAL)

    clock = struct.pack("<qqqqqIIIBBBB", START, -1, 0, 0, FLAT_AGAIN, YARD, 24, 13, 0, 1, 0, 0)
    setup = struct.pack("<HHIBBBBBBBB", 60, 0, LOOP_M, 0, 1, 1, 1, 1, 0, 0, 0)
    cur = struct.pack("<IIII", race_m - LAP24_M, 0, 1415 * 138, 1415)
    totals = struct.pack("<IIIIIHHHHHHBBH", race_m, hr_sum, hr_count, run_sum, best,
                         12, 10, 23, len(laps), 2, 2, 1, 0, 0)
    record = clock + setup + cur + totals + b"".join(laps)
    assert len(clock + setup + cur + totals) == 124 and len(record) == 124 + 16 * 23

    header = struct.pack("<4sHHII", b"BYRD", 1, len(laps), len(record), zlib.crc32(record))
    out = os.path.join(HERE, "left-off-race.bin")
    with open(out, "wb") as f:
        f.write(header + record)

    timed = [r for r, _, _ in OFFICIAL] + [r for r, _, _ in UNOFFICIAL]
    print(f"{out}: {len(header + record)} bytes")
    print(f"start {START}, flat again {FLAT_AGAIN}, race {FLAT_AGAIN - START} s")
    print(f"raceM {race_m}, cur.startM {race_m - LAP24_M}, laps {laps_m}")
    print(f"runSum {run_sum}, best {best}; after I'm still in: best {min(timed)}, "
          f"average {(sum(timed) + len(timed) // 2) // len(timed)} over {len(timed)} laps")


if __name__ == "__main__":
    main()
