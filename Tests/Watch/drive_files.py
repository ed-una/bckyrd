"""List the files on the watch's drive, to find the activity files a test session made.

    py drive_files.py list OUT.csv
        Open the drive, write every file's path, size and time to OUT.csv
        (read only), close the drive.
    py drive_files.py new BEFORE.csv
        List the files under Apps/BCKYRD/Activity/ that are not in BEFORE.csv:
        the activity files the session added. Read only.
    py drive_files.py delete BEFORE.csv
        Delete those new files, and only those (the .fit files and the .json
        summaries beside them). Nothing outside Activity/: never race.bin,
        settings.json or the .uapp. Edward's agreed exception (8 December 2026)
        to "never write to the watch's drive by hand", for test sessions only.

Opening the drive stops every app on the watch, as plugging into a computer does.
"""
import csv
import os
import sys
from pathlib import Path

sys.path.insert(0, os.path.join(os.environ["UNA_SDK"], "Utilities", "Scripts", "una_watch"))
import una_watch as uw   # noqa: E402

KEEP = {"race.bin", "settings.json"}


def walk(drive):
    root = Path(drive)
    rows = []
    for p in root.rglob("*"):
        if p.is_file():
            st = p.stat()
            rows.append((str(p.relative_to(root)).replace(os.sep, "/"), st.st_size, int(st.st_mtime)))
    return sorted(rows)


def new_files(drive, before_csv):
    with open(before_csv, newline="") as f:
        before = {r[0] for r in csv.reader(f)}
    return [r for r in walk(drive)
            if r[0] not in before and r[0].lower().startswith("apps/bckyrd/activity/")
            and Path(r[0]).name not in KEEP]


def main():
    what, path = sys.argv[1], sys.argv[2]
    w = uw.Watch(None, None)
    w.open(10.0)
    w.require_developer_mode()
    drive = uw.open_drive(w)
    try:
        if what == "list":
            rows = walk(drive)
            with open(path, "w", newline="") as f:
                csv.writer(f).writerows(rows)
            print(len(rows), "files listed")
        elif what in ("new", "delete"):
            rows = new_files(drive, path)
            for r in rows:
                print(f"{r[0]}  {r[1]} bytes")
            print(len(rows), "new files")
            if what == "delete":
                for r in rows:
                    (Path(drive) / r[0]).unlink()
                    print("deleted", r[0])
        else:
            raise SystemExit("list, new or delete")
    finally:
        uw.close_drive(w, drive)


if __name__ == "__main__":
    main()
