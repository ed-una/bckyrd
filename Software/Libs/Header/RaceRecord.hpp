/**
 ******************************************************************************
 * @file    RaceRecord.hpp
 * @brief   Everything a race has to remember: the clock, the settings it
 *          started with, each lap so far, and the totals. Saved to the race
 *          state file on every change and once a minute, so a restart, a
 *          flat battery or a computer plugged in can't lose the race.
 *
 * Pure C++: the laps are added here, and the summary and the lap list pages
 * are worked out here, so the host tests cover all of it. RaceStore writes
 * and reads the file (with SafeFile, so a power cut mid-save leaves the last
 * good copy).
 ******************************************************************************
 */

#ifndef RACE_RECORD_HPP
#define RACE_RECORD_HPP

#include <cstddef>
#include <cstdint>
#include <type_traits>

#include "RaceClock.hpp"
#include "RaceTypes.hpp"
#include "SDK/Interfaces/IFileSystem.hpp"

namespace Backyard
{

/// Laps kept one by one. A race past this still counts every lap in the
/// totals; only the lap list stops (300 is past 12 days of 60 minute laps).
constexpr uint16_t kMaxLaps = 300;

struct LapRecord {
    static constexpr uint8_t kClosed   = 1;   ///< finished before its bell
    static constexpr uint8_t kOfficial = 2;   ///< ran before any OUT
    static constexpr uint8_t kAuto     = 4;   ///< finished at distance
    /// Counted as finished with no finish press ("I'm still in"): NOT TIMED,
    /// and left out of the best and the average.
    static constexpr uint8_t kNotTimed = 8;

    uint32_t runSec  = 0;
    uint32_t restSec = 0;
    uint32_t distM   = 0;
    uint16_t avgHr   = 0;
    uint8_t  flags   = 0;
    uint8_t  pad     = 0;
};

/// The lap in progress, as it builds up.
struct LapProgress {
    uint32_t startM  = 0;   ///< race metres at the lap's bell
    uint32_t closeM  = 0;   ///< race metres at the finish (REST)
    uint32_t hrSum   = 0;   ///< heart rate over the run part
    uint32_t hrCount = 0;
};

struct RaceRecord {
    ClockState  clock;
    Race::Setup setup;            ///< as it was at the start
    LapProgress cur;
    uint32_t    raceM      = 0;   ///< filtered GPS metres since the start
    uint32_t    hrSum      = 0;   ///< heart rate over the whole race
    uint32_t    hrCount    = 0;
    uint32_t    runSumSec  = 0;   ///< official finished laps' run times, for the average
    uint32_t    bestSec    = 0;   ///< the fastest of them
    uint16_t    yards      = 0;   ///< official laps finished, NOT TIMED ones included
    uint16_t    extra      = 0;   ///< unofficial laps finished
    uint16_t    lapsEnded  = 0;   ///< laps ended by a bell (or the end), all of them
    uint16_t    lapCount   = 0;   ///< laps kept in laps[]
    uint16_t    fitParts   = 0;   ///< FIT files started for this race
    uint16_t    startDay   = 0;   ///< the start's local date
    uint8_t     startMonth = 0;
    uint8_t     autoOff    = 0;   ///< 1: the runner undid an "at distance" finish; this lap closes by button only
    uint16_t    untimed    = 0;   ///< of the official laps, those NOT TIMED (was padding before version 3)
    LapRecord   laps[kMaxLaps];
};
static_assert(std::is_trivially_copyable<RaceRecord>::value, "saved as it is");
static_assert(offsetof(RaceRecord, untimed) == 122 && offsetof(RaceRecord, laps) == 124,
              "the saved layout: the same in every version of the file");

/// The laps and totals, as the race goes.
namespace Record
{

/// A new race: forget the last one.
void reset(RaceRecord& r, const ClockState& clock, const Race::Setup& setup, uint16_t day, uint8_t month);
/// A lap starts (a bell) with the race at @p raceM.
void beginLap(RaceRecord& r);
/// The runner finished the lap.
void finishLap(RaceRecord& r);
/// The finish was undone.
void undoFinish(RaceRecord& r);
/// Lap @p lap ended (its bell, or the end of the race): add it.
void endLap(RaceRecord& r, uint32_t runSec, uint32_t restSec, bool closed, bool official, bool atDistance);
/// A heart rate reading; @p running: in the run part of a lap.
void addHr(RaceRecord& r, uint16_t bpm, bool running);
/// Laps @p fromLap (from 1) to the last one kept count as finished and
/// official: the runner says they finished them ("I'm still in"). A lap with
/// no finish press is NOT TIMED; a finished unofficial lap keeps its time.
void countFinished(RaceRecord& r, uint32_t fromLap);
/// The lap in progress's distance so far (to the finish, in REST).
uint32_t lapDistM(const RaceRecord& r, bool closed);
/// The lap in progress's average heart rate so far.
uint16_t lapAvgHr(const RaceRecord& r);

/// The totals for the summary and Last race.
Race::Summary summary(const RaceRecord& r, uint32_t raceSec, bool out);
/// Pages in the lap list: the laps kept, plus the one in progress.
uint16_t pageCount(const RaceRecord& r, bool inProgress);
/// Lap list page @p index (from 0). The page after the laps kept is the lap
/// in progress, from @p live.
Race::Yard page(const RaceRecord& r, uint16_t index, const Race::Yard& live);

} // namespace Record

/// The race state file.
class RaceStore
{
public:
    RaceStore(SDK::Interface::IFileSystem& fs, const char* path) : mFs(fs), mPath(path) {}

    /// Write @p r so that a power cut at any point leaves either it or the
    /// copy before it, whole.
    bool save(const RaceRecord& r);
    /// Read the race back. False if there is none, or it is damaged.
    bool load(RaceRecord& r);
    void remove();

private:
    SDK::Interface::IFileSystem& mFs;
    const char*                  mPath;
};

/// CRC-32 (the zip one), for the file's check.
/**
 * The last race's totals, for Home: written when a race ends, and kept when
 * the next one starts (race.bin then holds the new race). A discarded race
 * leaves the one before in place.
 */
class LastRaceStore
{
public:
    LastRaceStore(SDK::Interface::IFileSystem& fs, const char* path) : mFs(fs), mPath(path) {}

    bool save(const Race::Summary& s);
    /// False with no file, or a damaged one (@p s is then empty).
    bool load(Race::Summary& s);

private:
    SDK::Interface::IFileSystem& mFs;
    const char*                  mPath;
};

uint32_t crc32(const void* data, uint32_t size, uint32_t crc = 0);

} // namespace Backyard

#endif // RACE_RECORD_HPP
