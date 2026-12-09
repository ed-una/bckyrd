"""A small FIT reader: checks the header and CRC, counts the messages, and lists
the laps and the session. No dependencies.

    py fitcheck.py FILE.fit
"""
import struct
import sys
import datetime as dt

FIT_EPOCH = dt.datetime(1989, 12, 31, tzinfo=dt.timezone.utc)
NAMES = {0: "file_id", 18: "session", 19: "lap", 20: "record", 21: "event", 23: "device_info",
         34: "activity", 49: "file_creator", 12: "sport", 3: "user_profile", 22: "?22"}
BASE = {0x00: ("B", 1), 0x01: ("b", 1), 0x02: ("B", 1), 0x83: ("h", 2), 0x84: ("H", 2),
        0x85: ("i", 4), 0x86: ("I", 4), 0x07: (None, 1), 0x88: ("f", 4), 0x89: ("d", 8),
        0x0A: ("B", 1), 0x8B: ("H", 2), 0x8C: ("I", 4), 0x0D: (None, 1), 0x8E: ("q", 8),
        0x8F: ("Q", 8), 0x90: ("Q", 8)}
INVALID = {"B": 0xFF, "b": 0x7F, "H": 0xFFFF, "h": 0x7FFF, "I": 0xFFFFFFFF, "i": 0x7FFFFFFF}


def crc16(data, crc=0):
    table = [0x0000, 0xCC01, 0xD801, 0x1400, 0xF001, 0x3C00, 0x2800, 0xE401,
             0xA001, 0x6C00, 0x7800, 0xB401, 0x5000, 0x9C01, 0x8801, 0x4400]
    for b in data:
        tmp = table[crc & 0xF]; crc = (crc >> 4) & 0x0FFF; crc = crc ^ tmp ^ table[b & 0xF]
        tmp = table[crc & 0xF]; crc = (crc >> 4) & 0x0FFF; crc = crc ^ tmp ^ table[(b >> 4) & 0xF]
    return crc


def read(path):
    raw = open(path, "rb").read()
    hsize = raw[0]
    proto, profile, dsize, sig = struct.unpack("<BHI4s", raw[1:12])
    assert sig == b".FIT", "not a FIT file"
    if dsize == 0:
        print("  header: data size 0 (not filled in); reading to the end of the file less a CRC")
        dsize = len(raw) - hsize - 2
    elif hsize + dsize + 2 != len(raw):
        print(f"  header: data size {dsize}, file {len(raw)} B (expected {hsize + dsize + 2})")
    end = hsize + dsize
    ok_crc = crc16(raw[:end]) == struct.unpack("<H", raw[end:end + 2])[0]
    defs, msgs, pos, last_ts = {}, [], hsize, None
    while pos < end:
        h = raw[pos]; pos += 1
        if h & 0x80:   # compressed timestamp
            local, data = (h >> 5) & 3, True
        else:
            local = h & 0x0F
            if h & 0x40:
                dev = bool(h & 0x20)
                _, arch, gnum, n = struct.unpack("<BBHB", raw[pos:pos + 5]); pos += 5
                if arch:
                    gnum = struct.unpack(">H", raw[pos - 3:pos - 1])[0]
                fields = []
                for _ in range(n):
                    fields.append(tuple(raw[pos:pos + 3])); pos += 3
                devf = []
                if dev:
                    nd = raw[pos]; pos += 1
                    for _ in range(nd):
                        devf.append(tuple(raw[pos:pos + 3])); pos += 3
                defs[local] = (gnum, arch, fields, devf)
                continue
        gnum, arch, fields, devf = defs[local]
        vals = {}
        e = ">" if arch else "<"
        for num, size, bt in fields:
            fmt, bsz = BASE.get(bt, (None, 1))
            chunk = raw[pos:pos + size]; pos += size
            if fmt and size == bsz:
                v = struct.unpack(e + fmt, chunk)[0]
                vals[num] = None if INVALID.get(fmt) == v else v
            elif bt == 0x07:
                vals[num] = chunk.split(b"\0")[0].decode("utf-8", "replace")
            else:
                vals[num] = chunk
        for _, size, _ in devf:
            pos += size
        if 253 in vals and vals[253] is not None:
            last_ts = vals[253]
        msgs.append((gnum, vals))
    return ok_crc, proto, profile, msgs


def when(ts):
    return (FIT_EPOCH + dt.timedelta(seconds=ts)).strftime("%H:%M:%S") if ts else "-"


def main(path):
    ok, proto, profile, msgs = read(path)
    counts = {}
    for g, _ in msgs:
        counts[NAMES.get(g, g)] = counts.get(NAMES.get(g, g), 0) + 1
    print(f"{path}\n  CRC {'ok' if ok else 'BAD'}, protocol {proto}, profile {profile}, messages {counts}")
    for g, v in msgs:
        if g == 0:
            print(f"  file_id: type {v.get(0)}, manufacturer {v.get(1)}, created {when(v.get(4))}")
        if g == 21:
            print(f"  event {v.get(0)} type {v.get(1)} at {when(v.get(253))}")
    rec = [v for g, v in msgs if g == 20]
    if rec:
        hr = [v[3] for v in rec if v.get(3)]
        print(f"  records {len(rec)}: first {when(rec[0].get(253))}, last {when(rec[-1].get(253))}, "
              f"HR {min(hr) if hr else '-'}..{max(hr) if hr else '-'}, "
              f"last distance {(rec[-1].get(5) or 0) / 100:.1f} m")
    for g, v in msgs:
        if g == 19:
            name = v.get(253 + 1000)
            print(f"  lap {v.get(254)}: start {when(v.get(2))} end {when(v.get(253))} "
                  f"elapsed {(v.get(7) or 0) / 1000:.1f} s timer {(v.get(8) or 0) / 1000:.1f} s "
                  f"dist {(v.get(9) or 0) / 100:.1f} m avgHR {v.get(15)} trigger {v.get(24)} "
                  f"intensity {v.get(23)} sport {v.get(25)}"
                  + (f" other text fields {[x for k, x in v.items() if isinstance(x, str)]}"
                     if any(isinstance(x, str) for x in v.values()) else ""))
    for g, v in msgs:
        if g == 18:
            print(f"  session: start {when(v.get(2))} elapsed {(v.get(7) or 0) / 1000:.1f} s "
                  f"timer {(v.get(8) or 0) / 1000:.1f} s dist {(v.get(9) or 0) / 100:.1f} m "
                  f"laps {v.get(26)} avgHR {v.get(16)} maxHR {v.get(17)} sport {v.get(5)}")
        if g == 34:
            print(f"  activity: sessions {v.get(1)} at {when(v.get(253))}")


if __name__ == "__main__":
    for p in sys.argv[1:]:
        main(p)
