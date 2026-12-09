/**
 ******************************************************************************
 * @file    RaceSession.hpp
 * @brief   One race: the clock and the record kept together. Every bell adds
 *          the lap that ended to the record; a finish, an undo, the distance
 *          and the heart rate go to the lap in progress. Pure C++, so the
 *          host tests run whole races through it, restarts included.
 *
 * The service owns one RaceSession and one RaceRecord (static: the record is
 * about 5 KB). It calls tick() once a second, saves the record whenever
 * dirty() says something changed (and once a minute anyway), and hears about
 * each lap that ended through IRaceSink, to write the FIT laps.
 ******************************************************************************
 */

#ifndef RACE_SESSION_HPP
#define RACE_SESSION_HPP

#include <cstdint>

#include "RaceClock.hpp"
#include "RaceRecord.hpp"
#include "RaceTypes.hpp"

namespace Backyard
{

/// A lap that a bell (or the end of the race) has just ended.
struct LapEnd {
    uint32_t  lap       = 0;
    int64_t   startUtc  = 0;    ///< its bell
    int64_t   closedUtc = -1;   ///< the finish; -1: not finished
    int64_t   endUtc    = 0;    ///< the next bell, or the end of the race
    uint32_t  startM    = 0;    ///< race metres at its bell
    uint32_t  closeM    = 0;    ///< race metres at the finish (as endM if not finished)
    uint32_t  endM      = 0;    ///< race metres at its end
    LapRecord record;
};

class IRaceSink
{
public:
    virtual ~IRaceSink() = default;
    virtual void onLapEnded(const LapEnd& lap) = 0;
};

/// A race left off this long (the watch flat, or forgotten) ends at the time
/// the watch went off, rather than counting every bell since as a lap.
constexpr int64_t  kLeftOffSec  = 12 * 3600;
/// GPS in rests Off: the receiver is back on this long before the bell, so
/// it has a fix by GO.
constexpr uint32_t kGpsWakeSec  = 120;
/// "Charge in this rest" below these battery levels (percent).
constexpr int      kChargeLowPct     = 40;
constexpr int      kChargeVeryLowPct = 20;

enum class ChargePrompt : uint8_t { None, Low, VeryLow };

class RaceSession : private IClockListener
{
public:
    explicit RaceSession(RaceRecord& record);

    void setSink(IRaceSink* sink) { mSink = sink; }

    /// A new race: lap 1 starts at @p startUtc (now, or a timed start).
    void begin(int64_t startUtc, const Race::Setup& setup, int64_t nowUtc, uint16_t day, uint8_t month);
    /// Carry on with the race in the record (loaded from the file). False if
    /// there is none, or it has ended. Call tick() next: bells that rang while the watch was
    /// off end their laps then, and an open lap among them is OUT. With a race
    /// length, a race whose end came while the watch was off ends on that
    /// tick (TickResult::ended), finished or OUT as it would have been.
    bool resume();
    /// Forget the race (after it ends, or is thrown away).
    void clear();

    TickResult tick(int64_t nowUtc);
    bool       close(CloseBy by);
    bool       undo();
    /// End the race: the lap in progress goes in as it is.
    void       finish();
    /// Call after resume(), before tick(). A race left off for kLeftOffSec or
    /// more ends at the time the watch went off (the last time saved): the
    /// lap in progress goes in as it is, and an open official lap is OUT, as
    /// its bell would have made it. True if it ended.
    bool       endIfLeftOff(int64_t nowUtc);
    /// "I'm still in": the runner is OUT, but finished every lap since. The
    /// OUT lap and every lap since count as finished and official (NOT TIMED
    /// where there was no finish press), and the lap in progress is
    /// official. False if not OUT, or the race is over.
    bool       stillIn();

    /// GPS metres from the distance filter. Only metres run count: in RUN,
    /// lap and race. Metres in a finish's Undo are held aside, and count if
    /// the finish is undone. Metres in a rest are not counted.
    void addDistance(uint32_t metres);
    void addHr(uint16_t bpm);
    /// "At distance": the lap is long enough, and could really have been run.
    /// Finishes it and returns true.
    bool autoClose();

    /// The race needs the GPS receiver on now. With GPS in rests Off, a rest
    /// doesn't, from the end of the finish's Undo until kGpsWakeSec before
    /// the bell. Never off in RUN; off throughout with GPS Off.
    bool wantsGps() const;
    /// "Charge in this rest": checked once a rest, when the finish's Undo is
    /// over. @p soc: the battery, percent (below 0: not known yet, check
    /// again later). Nothing while charging, or on the race's last lap.
    ChargePrompt chargePrompt(int soc, bool charging);

    /// Something to save since the last clearDirty().
    bool dirty() const { return mDirty; }
    void clearDirty() { mDirty = false; }

    const RaceClock&  clock() const { return mClock; }
    const RaceRecord& record() const { return mRecord; }
    bool              active() const { return mClock.active(); }

    /// The lap in progress, as a lap list page.
    Race::Yard     liveLap() const;
    uint32_t       lapDistM() const;
    Race::Summary  summary() const;

private:
    void onLapEnded(uint32_t lap, int64_t bellUtc, int64_t closedUtc, bool official) override;
    void endLap(uint32_t lap, int64_t endUtc, int64_t closedUtc, bool official);
    void endRace(bool caught);
    void sync();

    RaceRecord& mRecord;
    RaceClock   mClock;
    IRaceSink*  mSink      = nullptr;
    bool        mDirty     = false;
    uint32_t    mHeldM     = 0;   ///< metres in the Undo after a finish, until it is over
    uint32_t    mPromptLap = 0;   ///< the lap whose rest has been checked for "Charge in this rest"
};

} // namespace Backyard

#endif // RACE_SESSION_HPP
