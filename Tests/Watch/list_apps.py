"""Open the watch's drive, list Apps/ and the .uapp files (read only), close it."""
import os, sys
from pathlib import Path
sys.path.insert(0, os.path.join(os.environ["UNA_SDK"], "Utilities", "Scripts", "una_watch"))
import una_watch as uw
w = uw.Watch(None, None); w.open(10.0); w.require_developer_mode()
drive = uw.open_drive(w)
try:
    apps = Path(drive) / "Apps"
    dirs = sorted(p for p in apps.iterdir() if p.is_dir()) if apps.exists() else []
    print(len(dirs), "folders in Apps")
    n = sum(1 for d in dirs for f in d.glob("*.uapp"))
    print(n, ".uapp files")
    for f in (apps / "BCKYRD").glob("*") if (apps / "BCKYRD").exists() else []:
        print("BCKYRD:", f.name, f.stat().st_size if f.is_file() else "dir")
    print("root:", sorted(p.name for p in Path(drive).iterdir()))
finally:
    uw.close_drive(w, drive)
