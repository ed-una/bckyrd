/**
 ******************************************************************************
 * @file    RaceClock.hpp
 * @brief   The backyard race clock: bells, laps, OUT and the warnings. Pure
 *          C++, no kernel, so the host tests run it through whole races.
 *
 * The rules it keeps:
 *  - Bell n rings at start + n x lap time, worked out from the start every
 *    time, never added up lap by lap. Lap n runs from bell n-1 to bell n.
 *  - The runner finishes a lap (close()) before its bell, then rests until
 *    the bell, when the next lap starts. A finish can be undone for 10 s,
 *    but never across a bell.
 *  - A bell that rings while the lap is still open puts the runner OUT. The
 *    clock carries on, bell to bell, and the laps after OUT are unofficial.
 *  - With a race length, the race ends with its last lap: when that lap is
 *    finished and its Undo is over (at the finish: no rest, no bell), or at
 *    its bell if it is not finished (OUT, if it was official). The end bell
 *    is a bell like any other: start + last lap x lap time.
 *  - The clock never stops, and never goes back: a time earlier than one it
 *    has already seen counts as that time, so a change of the watch's clock
 *    can neither ring a bell twice nor skip one. (The service gives it a
 *    steady time as well: see RaceTime.)
 *
 * tick() is called once a second with the time; it reports the bells that
 * rang (to the listener, one call per lap that ended) and the warning that is
 * due. close(), undo() and finish() act at the time of the last tick().
 ******************************************************************************
 */

#ifndef RACE_CLOCK_HPP
#define RACE_CLOCK_HPP

#include <cstdint>

namespace Backyard
{

constexpr uint32_t kUndoSec      = 10;   ///< a finish can be undone for this long
constexpr uint32_t kMinRunSec    = 10;   ///< no lap is finished in its first 10 s: that press was for the lap before
constexpr uint32_t kFiveMinSec   = 300;
constexpr uint32_t kOneMinSec    = 60;
constexpr uint32_t kCountdownSec = 10;
/// A warning more than this late (the watch was off, or busy) is skipped.
constexpr uint32_t kLateSec      = 10;
/// The start's GO may be this late: "Start now" can start up to 29 s back
/// (see snapToMinute), and the runner still gets GO.
constexpr uint32_t kStartLateSec = 30;

/// "Start now" starts on the nearest whole minute: 15:00:10 is 15:00:00 and
/// 15:00:50 is 15:01:00 (with a short countdown), so the bells match the
/// race director's. Half a minute rounds up.
inline int64_t snapToMinute(int64_t utc)
{
    const int64_t r = utc % 60;
    return r < 30 ? utc - r : utc - r + 60;
}

enum class Phase : uint8_t { Idle, Waiting, Run, Rest, Finished };

enum class Warning : uint8_t { None, FiveMin, OneMin, Countdown, Go };

enum class CloseBy : uint8_t { Button, Distance };

/// Everything the clock needs to carry on after a restart. Saved in the race
/// state file as it is.
struct ClockState {
    int64_t  startUtc  = 0;      ///< bell 0: lap 1 starts
    int64_t  closedUtc = -1;     ///< when the lap in progress was finished; -1: open
    int64_t  undoUntil = 0;      ///< the finish can be undone before this time
    int64_t  endUtc    = 0;      ///< when the race ended
    int64_t  lastUtc   = 0;      ///< the latest time the clock has seen
    uint32_t yardSec   = 3600;
    uint32_t lap       = 0;      ///< the lap in progress, from 1; 0 before the start
    uint32_t outLap    = 0;      ///< the lap the bell caught; 0: not out
    uint8_t  closedBy  = 0;      ///< CloseBy
    bool     active    = false;  ///< a race is set up
    bool     finished  = false;
};

/// What one tick() found.
struct TickResult {
    Warning  warning   = Warning::None;
    uint32_t countdown = 0;      ///< Countdown: seconds to the bell, 1 to 10
    uint32_t bells     = 0;      ///< bells that rang (the start counts as one)
    bool     out       = false;  ///< the runner went OUT on this tick
    bool     ended     = false;  ///< the race reached its length on this tick: it is over
};

/// Told about each lap as its bell ends it.
class IClockListener
{
public:
    virtual ~IClockListener() = default;
    /// Lap @p lap ended at @p bellUtc. @p closedUtc: when the runner finished
    /// it, -1 if not. @p official: it ran before any OUT.
    virtual void onLapEnded(uint32_t lap, int64_t bellUtc, int64_t closedUtc, bool official) = 0;
    /// The start's bell rang: lap 1 began at @p startUtc.
    virtual void onStarted(int64_t startUtc) { (void)startUtc; }
};

class RaceClock
{
public:
    void setListener(IClockListener* listener) { mListener = listener; }

    /// Set a race up: lap 1 starts at @p startUtc (now, or later for a timed
    /// start), every @p yardSec. @p nowUtc is the time now. @p lastLap: the
    /// race ends with this lap; 0: no limit.
    void start(int64_t startUtc, uint32_t yardSec, int64_t nowUtc, uint32_t lastLap = 0);
    /// Carry on from a saved state (call tick() next, with the time now).
    void restore(const ClockState& state, uint32_t lastLap = 0)
    {
        mS       = state;
        mLastLap = lastLap;
    }
    const ClockState& state() const { return mS; }
    /// Forget the race.
    void clear()
    {
        mS       = ClockState{};
        mLastLap = 0;
    }

    /// Move the clock on to @p nowUtc.
    TickResult tick(int64_t nowUtc);
    /// The runner finished the lap, at the time of the last tick. False if
    /// there is no open lap, or it is in its first kMinRunSec.
    bool close(CloseBy by);
    /// Undo the finish, while it can be undone.
    bool undo();
    /// The race ends, at the time of the last tick. @p caught: the lap in
    /// progress counts as caught by its bell, so an open official lap is OUT
    /// (a race left off for hours, whose bells rang with the watch off).
    void finish(bool caught = false);
    /// "I'm still in": the runner is official again from the lap in
    /// progress. False if not OUT, or the race is over.
    bool clearOut();

    // -- What the clock shows, as of the last tick -------------------------------
    Phase    phase() const;
    bool     active() const { return mS.active; }
    uint32_t lap() const { return mS.lap; }
    bool     out() const { return mS.outLap != 0; }
    uint32_t outLap() const { return mS.outLap; }
    bool     closed() const { return mS.closedUtc >= 0; }
    CloseBy  closedBy() const { return static_cast<CloseBy>(mS.closedBy); }
    int64_t  now() const { return mS.lastUtc; }
    int64_t  startUtc() const { return mS.startUtc; }
    uint32_t yardSec() const { return mS.yardSec; }
    /// The race's last lap; 0: no limit.
    uint32_t lastLap() const { return mLastLap; }
    /// The lap in progress is the race's last.
    bool     onLastLap() const { return mLastLap != 0 && mS.lap >= mLastLap; }
    /// Bell @p n: start + n x lap time.
    int64_t  bellUtc(uint32_t n) const
    {
        return mS.startUtc + static_cast<int64_t>(n) * static_cast<int64_t>(mS.yardSec);
    }
    /// The next bell, or the start before it.
    int64_t  nextBellUtc() const { return bellUtc(mS.lap); }
    /// Seconds to the next bell (or to the start).
    uint32_t secLeft() const;
    /// RUN: since the bell. REST: the lap's run time (bell to finish).
    uint32_t runSec() const;
    /// REST: since the finish.
    uint32_t restSec() const;
    /// Seconds the finish can still be undone; 0 if it can't.
    uint32_t undoLeft() const;
    /// Since the start (to the end once finished).
    uint32_t raceSec() const;

private:
    /// The race is over at @p endUtc: the last lap ends there.
    void end(int64_t endUtc);

    IClockListener* mListener = nullptr;
    ClockState      mS;
    uint32_t        mLastLap  = 0;
};

/**
 * A steady time for the race: the watch's clock read once (anchor()), then
 * moved on by the system's millisecond counter, which a change of the
 * clock does not touch.
 *
 * The counter drifts a little (a few seconds a day), and the watch's clock
 * is kept right by GPS, so sync() follows the clock when the two are less
 * than kSyncMaxSec apart. A bigger difference is a change of the clock (set
 * by hand, or a bad fix), and is ignored.
 */
class RaceTime
{
public:
    static constexpr int64_t kSyncMaxSec = 60;

    void anchor(int64_t wallUtc, uint32_t monoMs)
    {
        mWall     = wallUtc;
        mMono     = monoMs;
        mAnchored = true;
    }
    /// Follow the watch's clock if it is close. True if it was followed.
    bool sync(int64_t wallUtc, uint32_t monoMs)
    {
        const int64_t diff = wallUtc - now(monoMs);
        if (diff == 0 || diff > kSyncMaxSec || diff < -kSyncMaxSec) {
            return false;
        }
        anchor(wallUtc, monoMs);
        return true;
    }
    bool anchored() const { return mAnchored; }
    /// The time now, from the counter's @p monoMs.
    int64_t now(uint32_t monoMs) const
    {
        return mWall + static_cast<int64_t>(static_cast<uint32_t>(monoMs - mMono) / 1000u);
    }

private:
    int64_t  mWall     = 0;
    uint32_t mMono     = 0;
    bool     mAnchored = false;
};

} // namespace Backyard

#endif // RACE_CLOCK_HPP
