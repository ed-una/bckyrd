/**
 ******************************************************************************
 * @file    RaceRecord.cpp
 * @brief   The race's laps and totals, and the race state file (see
 *          RaceRecord.hpp).
 ******************************************************************************
 */

#include "RaceRecord.hpp"

#include <cstddef>
#include <cstring>
#include <memory>

#include "SafeFile.hpp"

namespace Backyard
{

namespace Record
{

void reset(RaceRecord& r, const ClockState& clock, const Race::Setup& setup, uint16_t day, uint8_t month)
{
    // Field by field rather than "r = RaceRecord{}": the record is about 5 KB
    // and the service stack is small.
    std::memset(static_cast<void*>(&r), 0, sizeof(r));
    r.clock      = clock;
    r.setup      = setup;
    r.startDay   = day;
    r.startMonth = month;
}

void beginLap(RaceRecord& r)
{
    r.cur        = LapProgress{};
    r.cur.startM = r.raceM;
    r.autoOff    = 0;
}

void finishLap(RaceRecord& r)
{
    r.cur.closeM = r.raceM;
}

void undoFinish(RaceRecord& r)
{
    r.cur.closeM = 0;
}

uint32_t lapDistM(const RaceRecord& r, bool closed)
{
    const uint32_t to = closed ? r.cur.closeM : r.raceM;
    return to > r.cur.startM ? to - r.cur.startM : 0;
}

uint16_t lapAvgHr(const RaceRecord& r)
{
    return r.cur.hrCount > 0 ? static_cast<uint16_t>((r.cur.hrSum + r.cur.hrCount / 2) / r.cur.hrCount) : 0;
}

void endLap(RaceRecord& r, uint32_t runSec, uint32_t restSec, bool closed, bool official, bool atDistance)
{
    LapRecord lap;
    lap.runSec  = runSec;
    lap.restSec = restSec;
    lap.distM   = lapDistM(r, closed);
    lap.avgHr   = lapAvgHr(r);
    lap.flags   = static_cast<uint8_t>((closed ? LapRecord::kClosed : 0) | (official ? LapRecord::kOfficial : 0)
                                     | (closed && atDistance ? LapRecord::kAuto : 0));

    if (closed && official) {
        ++r.yards;
        r.runSumSec += runSec;
        if (r.bestSec == 0 || runSec < r.bestSec) {
            r.bestSec = runSec;
        }
    } else if (closed) {
        ++r.extra;
    }
    ++r.lapsEnded;
    if (r.lapCount < kMaxLaps) {
        r.laps[r.lapCount++] = lap;
    }
}

void countFinished(RaceRecord& r, uint32_t fromLap)
{
    for (uint32_t i = fromLap > 0 ? fromLap - 1 : 0; i < r.lapCount; ++i) {
        LapRecord& lap      = r.laps[i];
        const bool closed   = (lap.flags & LapRecord::kClosed) != 0;
        const bool official = (lap.flags & LapRecord::kOfficial) != 0;
        if (closed && official) {
            continue;
        }
        ++r.yards;
        if (closed) {
            // Finished after OUT: its time is real, so it counts for the best
            // and the average.
            if (r.extra > 0) {
                --r.extra;
            }
            r.runSumSec += lap.runSec;
            if (r.bestSec == 0 || lap.runSec < r.bestSec) {
                r.bestSec = lap.runSec;
            }
        } else {
            // The bell caught it, as far as the watch knows: finished, but when
            // is not known.
            ++r.untimed;
            lap.flags = static_cast<uint8_t>(lap.flags | LapRecord::kClosed | LapRecord::kNotTimed);
        }
        lap.flags = static_cast<uint8_t>(lap.flags | LapRecord::kOfficial);
    }
}

void addHr(RaceRecord& r, uint16_t bpm, bool running)
{
    if (bpm == 0) {
        return;
    }
    r.hrSum += bpm;
    ++r.hrCount;
    if (running) {
        r.cur.hrSum += bpm;
        ++r.cur.hrCount;
    }
}

Race::Summary summary(const RaceRecord& r, uint32_t raceSec, bool out)
{
    Race::Summary s;
    s.yards    = r.yards;
    s.extra    = r.extra;
    s.out      = out;
    s.totalSec = raceSec;
    s.totalM   = r.raceM;
    s.bestSec  = r.bestSec;
    // The average is over the laps with a time: NOT TIMED ones are left out.
    const uint32_t timed = r.yards > r.untimed ? static_cast<uint32_t>(r.yards - r.untimed) : 0u;
    s.avgSec   = timed > 0 ? (r.runSumSec + timed / 2u) / timed : 0;
    s.avgHr    = r.hrCount > 0 ? static_cast<uint16_t>((r.hrSum + r.hrCount / 2) / r.hrCount) : 0;
    s.day      = r.startDay;
    s.month    = r.startMonth;
    return s;
}

uint16_t pageCount(const RaceRecord& r, bool inProgress)
{
    return static_cast<uint16_t>(r.lapCount + (inProgress ? 1 : 0));
}

Race::Yard page(const RaceRecord& r, uint16_t index, const Race::Yard& live)
{
    if (index >= r.lapCount) {
        return live;
    }
    const LapRecord& lap = r.laps[index];
    Race::Yard y;
    y.number   = static_cast<uint16_t>(index + 1);
    y.runSec   = lap.runSec;
    y.restSec  = lap.restSec;
    y.distM    = lap.distM;
    y.avgHr    = lap.avgHr;
    y.official = (lap.flags & LapRecord::kOfficial) != 0;
    y.closed   = (lap.flags & LapRecord::kClosed) != 0;
    y.running  = false;
    y.timed    = (lap.flags & LapRecord::kNotTimed) == 0;
    return y;
}

} // namespace Record

// -----------------------------------------------------------------------------
// The file: a header, then the record up to its last lap kept.

namespace
{
constexpr uint32_t kMagic   = 0x44525942;   // "BYRD"
// The layout is the same in every version; what changed is the meaning of
// bytes that were padding before.
// 2 (rc2): Setup has the race length. A version 1 file (rc1) is read as No
//   limit.
// 3 (rc3): Setup's last byte is "GPS in rests", and the record counts NOT
//   TIMED laps. A version 1 or 2 file is read with GPS in rests Off and no
//   NOT TIMED laps.
constexpr uint16_t kVersion   = 3;
constexpr uint16_t kVersionV2 = 2;
constexpr uint16_t kVersionV1 = 1;

struct Header {
    uint32_t magic;
    uint16_t version;
    uint16_t lapCount;
    uint32_t size;     ///< bytes after the header
    uint32_t crc;      ///< of those bytes
};

uint32_t payloadSize(uint16_t lapCount)
{
    return static_cast<uint32_t>(offsetof(RaceRecord, laps) + lapCount * sizeof(LapRecord));
}

bool writeAll(SDK::Interface::IFile& f, const void* data, size_t size)
{
    size_t written = 0;
    return f.write(static_cast<const char*>(data), size, written) && written == size;
}
} // namespace

uint32_t crc32(const void* data, uint32_t size, uint32_t crc)
{
    const auto* p = static_cast<const uint8_t*>(data);
    crc = ~crc;
    for (uint32_t i = 0; i < size; ++i) {
        crc ^= p[i];
        for (int b = 0; b < 8; ++b) {
            crc = (crc >> 1) ^ (0xEDB88320u & (0u - (crc & 1u)));
        }
    }
    return ~crc;
}

bool RaceStore::save(const RaceRecord& r)
{
    const uint16_t laps = r.lapCount <= kMaxLaps ? r.lapCount : kMaxLaps;
    Header h;
    h.magic    = kMagic;
    h.version  = kVersion;
    h.lapCount = laps;
    h.size     = payloadSize(laps);
    h.crc      = crc32(&r, h.size);

    auto f = SafeFile::begin(mFs, mPath);
    if (!f) {
        return false;
    }
    const bool ok = writeAll(*f, &h, sizeof(h)) && writeAll(*f, &r, h.size);
    return SafeFile::commit(mFs, std::move(f), mPath, ok);
}

bool RaceStore::load(RaceRecord& r)
{
    SafeFile::recover(mFs, mPath);
    auto f = mFs.file(mPath);
    if (!f || !f->exist() || !f->open(false, false)) {
        return false;
    }
    Header h {};
    size_t got = 0;
    bool ok = f->read(reinterpret_cast<char*>(&h), sizeof(h), got) && got == sizeof(h);
    ok = ok && h.magic == kMagic && (h.version == kVersion || h.version == kVersionV2 || h.version == kVersionV1)
         && h.lapCount <= kMaxLaps && h.size == payloadSize(h.lapCount);
    if (ok) {
        std::memset(static_cast<void*>(&r), 0, sizeof(r));
        ok = f->read(reinterpret_cast<char*>(&r), h.size, got) && got == h.size
             && crc32(&r, h.size) == h.crc && r.lapCount == h.lapCount;
    }
    f->close();
    if (!ok) {
        std::memset(static_cast<void*>(&r), 0, sizeof(r));
        return false;
    }
    // Bytes that were padding in an older file: whatever they hold means nothing.
    if (h.version == kVersionV1) {
        r.setup.raceMin = 0;
    }
    if (h.version == kVersionV1 || h.version == kVersionV2) {
        r.setup.gpsInRests = false;
        r.untimed          = 0;
    }
    return true;
}

void RaceStore::remove()
{
    SafeFile::remove(mFs, mPath);
}

// -----------------------------------------------------------------------------
// The last race: a header and one Summary.

namespace
{
constexpr uint32_t kLastMagic   = 0x5453414C;   // "LAST"
constexpr uint16_t kLastVersion = 1;
} // namespace

bool LastRaceStore::save(const Race::Summary& s)
{
    Header h;
    h.magic    = kLastMagic;
    h.version  = kLastVersion;
    h.lapCount = 0;
    h.size     = sizeof(Race::Summary);
    h.crc      = crc32(&s, h.size);

    auto f = SafeFile::begin(mFs, mPath);
    if (!f) {
        return false;
    }
    const bool ok = writeAll(*f, &h, sizeof(h)) && writeAll(*f, &s, h.size);
    return SafeFile::commit(mFs, std::move(f), mPath, ok);
}

bool LastRaceStore::load(Race::Summary& s)
{
    s = Race::Summary{};
    SafeFile::recover(mFs, mPath);
    auto f = mFs.file(mPath);
    if (!f || !f->exist() || !f->open(false, false)) {
        return false;
    }
    Header        h {};
    Race::Summary read {};
    size_t        got = 0;
    bool ok = f->read(reinterpret_cast<char*>(&h), sizeof(h), got) && got == sizeof(h);
    ok = ok && h.magic == kLastMagic && h.version == kLastVersion && h.size == sizeof(Race::Summary);
    ok = ok && f->read(reinterpret_cast<char*>(&read), h.size, got) && got == h.size
         && crc32(&read, h.size) == h.crc;
    f->close();
    if (ok) {
        s = read;
    }
    return ok;
}

} // namespace Backyard
