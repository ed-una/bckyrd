"""Open the watch's USB drive, copy FIT files off (never write to the drive), close it."""
import os, shutil, sys
from pathlib import Path
sys.path.insert(0, os.path.join(os.environ["UNA_SDK"], "Utilities", "Scripts", "una_watch"))
import una_watch as uw

dest = Path(sys.argv[1]); dest.mkdir(parents=True, exist_ok=True)
w = uw.Watch(None, None)
w.open(10.0)
w.require_developer_mode()
drive = uw.open_drive(w)
try:
    fits = sorted(Path(drive).rglob("*.fit"), key=lambda p: p.stat().st_mtime, reverse=True)
    for p in fits[:40]:
        rel = p.relative_to(drive)
        print(rel, p.stat().st_size)
        out = dest / str(rel).replace(os.sep, "__")
        shutil.copyfile(p, out)
finally:
    uw.close_drive(w, drive)
print("done")
