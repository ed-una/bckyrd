"""The battery's draw in time windows, from a battery logger's day log (a CSV).

    py battery_windows.py DAY.csv A=17:02-17:10 B=17:20-17:28 C=17:35-17:43

Times are the watch's local time, HH:MM or HH:MM:SS. The log has one row
every 30 s with the fuel gauge's figures. For each window this prints:

  - the draw: the average of batt_avg_ma_x10 (the gauge's own average current,
    negative while draining), shown as a positive mA;
  - the drop in batt_mah (the charge left) over the window, as mA (whole mAh
    only, so about 2 mAh in 8 minutes: a rough check);
  - how many rows it used, and how many it left out (charging, or not measured).

The draw is the figure to compare between windows. Read only: copy the CSV
off the watch first (from Explorer when the watch's drive is open).
"""
import csv
import sys
from datetime import datetime, timedelta, timezone


def hms(text):
    parts = [int(p) for p in text.split(":")]
    while len(parts) < 3:
        parts.append(0)
    return parts[0] * 3600 + parts[1] * 60 + parts[2]


def main():
    path, specs = sys.argv[1], sys.argv[2:]
    rows = []
    with open(path, newline="") as f:
        lines = (ln for ln in f if not ln.startswith("#"))
        for r in csv.DictReader(lines):
            utc = int(r["utc"])
            local = datetime.fromtimestamp(utc, timezone.utc) + timedelta(minutes=int(r["utc_off_min"]))
            r["sec"] = local.hour * 3600 + local.minute * 60 + local.second
            r["clock"] = local.strftime("%H:%M:%S")
            rows.append(r)
    if not rows:
        raise SystemExit("no rows")
    print(f"{path}: {len(rows)} rows, {rows[0]['clock']} to {rows[-1]['clock']}")
    for spec in specs:
        name, span = spec.split("=")
        a, b = (hms(t) for t in span.split("-"))
        inside = [r for r in rows if a <= r["sec"] <= b]
        used = [r for r in inside if r["charging"] == "0" and r["batt_avg_ma_x10"] != "-1"]
        if not used:
            print(f"{name}: no usable rows ({len(inside)} in the window)")
            continue
        # The gauge counts a drain as negative: shown here as a positive draw.
        avg = -sum(int(r["batt_avg_ma_x10"]) for r in used) / len(used) / 10.0
        hours = (used[-1]["sec"] - used[0]["sec"]) / 3600.0
        mah = int(used[0]["batt_mah"]) - int(used[-1]["batt_mah"])
        drop = f"{mah / hours:.1f} mA ({mah} mAh in {hours * 60:.1f} min)" if hours > 0 else "-"
        print(f"{name} {used[0]['clock']}-{used[-1]['clock']}: draw {avg:.1f} mA (gauge average), "
              f"charge drop {drop}, {len(used)} rows used, {len(inside) - len(used)} left out")


if __name__ == "__main__":
    main()
