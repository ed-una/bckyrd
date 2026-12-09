/**
 ******************************************************************************
 * @file    RaceClock.cpp
 * @brief   The backyard race clock (see RaceClock.hpp).
 ******************************************************************************
 */

#include "RaceClock.hpp"

namespace Backyard
{

void RaceClock::start(int64_t startUtc, uint32_t yardSec, int64_t nowUtc, uint32_t lastLap)
{
    mS           = ClockState{};
    mLastLap     = lastLap;
    mS.startUtc  = startUtc;
    mS.yardSec   = yardSec > 0 ? yardSec : 1;
    mS.lastUtc   = nowUtc < startUtc ? nowUtc : startUtc;
    mS.active    = true;
}

TickResult RaceClock::tick(int64_t nowUtc)
{
    TickResult r;
    if (!mS.active || mS.finished) {
        return r;
    }
    // The clock never goes back.
    if (nowUtc < mS.lastUtc) {
        nowUtc = mS.lastUtc;
    }
    const int64_t prevUtc = mS.lastUtc;

    // The last lap was finished and its Undo is over: the race is complete,
    // at the finish. Its Undo ends at its bell at the latest, so this comes
    // before that bell is looked at.
    if (onLastLap() && mS.closedUtc >= 0 && nowUtc >= mS.undoUntil) {
        mS.lastUtc = nowUtc;
        end(mS.closedUtc);
        r.ended = true;
        return r;
    }

    // Every bell up to now, in order: each ends the lap in progress.
    for (;;) {
        const int64_t bell = bellUtc(mS.lap);
        if (nowUtc < bell) {
            break;
        }
        if (mS.lap == 0) {
            if (mListener) {
                mListener->onStarted(mS.startUtc);
            }
        } else if (onLastLap()) {
            // The end bell, with the last lap not finished: the race is over.
            const bool official = mS.outLap == 0;
            mS.lastUtc = nowUtc;
            end(mS.closedUtc >= 0 ? mS.closedUtc : bell);
            if (mS.closedUtc < 0 && official) {
                mS.outLap = mS.lap;
                r.out     = true;
            }
            ++r.bells;
            r.ended = true;
            return r;
        } else {
            const bool official = mS.outLap == 0;
            if (mListener) {
                mListener->onLapEnded(mS.lap, bell, mS.closedUtc, official);
            }
            if (mS.closedUtc < 0 && official) {
                mS.outLap = mS.lap;
                r.out     = true;
            }
        }
        ++mS.lap;
        mS.closedUtc = -1;
        mS.undoUntil = 0;
        ++r.bells;
    }
    mS.lastUtc = nowUtc;

    // The warning due now. A bell that rang on this tick is GO, unless it rang
    // long ago (the watch was off).
    if (r.bells > 0) {
        const uint32_t late = mS.lap == 1 ? kStartLateSec : kLateSec;
        if (nowUtc - bellUtc(mS.lap - 1) <= static_cast<int64_t>(late)) {
            r.warning = Warning::Go;
        }
        return r;
    }
    // The last lap is finished: the race ends with its Undo. No warnings.
    if (onLastLap() && mS.closedUtc >= 0) {
        return r;
    }
    const int64_t target   = nextBellUtc();
    const int64_t left     = target - nowUtc;
    const int64_t prevLeft = target - prevUtc;
    const auto crossed = [&](int64_t mark) {
        return prevLeft > mark && left <= mark && left > mark - static_cast<int64_t>(kLateSec);
    };
    if (left >= 1 && left <= static_cast<int64_t>(kCountdownSec) && left < prevLeft) {
        r.warning   = Warning::Countdown;
        r.countdown = static_cast<uint32_t>(left);
    } else if (crossed(kOneMinSec)) {
        r.warning = Warning::OneMin;
    } else if (crossed(kFiveMinSec)) {
        r.warning = Warning::FiveMin;
    }
    return r;
}

bool RaceClock::close(CloseBy by)
{
    if (!mS.active || mS.finished || mS.lap == 0 || mS.closedUtc >= 0) {
        return false;
    }
    if (runSec() < kMinRunSec) {
        return false;
    }
    mS.closedUtc = mS.lastUtc;
    mS.closedBy  = static_cast<uint8_t>(by);
    const int64_t until = mS.lastUtc + static_cast<int64_t>(kUndoSec);
    const int64_t bell  = nextBellUtc();
    mS.undoUntil = until < bell ? until : bell;
    return true;
}

bool RaceClock::undo()
{
    if (!mS.active || mS.finished || mS.closedUtc < 0 || mS.lastUtc >= mS.undoUntil) {
        return false;
    }
    mS.closedUtc = -1;
    mS.undoUntil = 0;
    return true;
}

void RaceClock::end(int64_t endUtc)
{
    const bool official = mS.outLap == 0;
    mS.finished  = true;
    mS.endUtc    = endUtc;
    mS.undoUntil = 0;
    if (mListener) {
        mListener->onLapEnded(mS.lap, endUtc, mS.closedUtc, official);
    }
}

void RaceClock::finish(bool caught)
{
    if (!mS.active || mS.finished) {
        return;
    }
    if (caught && mS.lap > 0 && mS.closedUtc < 0 && mS.outLap == 0) {
        mS.outLap = mS.lap;
    }
    mS.finished  = true;
    mS.endUtc    = mS.lastUtc;
    mS.undoUntil = 0;
}

bool RaceClock::clearOut()
{
    if (!mS.active || mS.finished || mS.outLap == 0) {
        return false;
    }
    mS.outLap = 0;
    return true;
}

Phase RaceClock::phase() const
{
    if (!mS.active) {
        return Phase::Idle;
    }
    if (mS.finished) {
        return Phase::Finished;
    }
    if (mS.lap == 0) {
        return Phase::Waiting;
    }
    return mS.closedUtc >= 0 ? Phase::Rest : Phase::Run;
}

uint32_t RaceClock::secLeft() const
{
    if (!mS.active || mS.finished) {
        return 0;
    }
    const int64_t left = nextBellUtc() - mS.lastUtc;
    return left > 0 ? static_cast<uint32_t>(left) : 0;
}

uint32_t RaceClock::runSec() const
{
    if (mS.lap == 0) {
        return 0;
    }
    const int64_t from = bellUtc(mS.lap - 1);
    const int64_t to   = mS.closedUtc >= 0 ? mS.closedUtc : (mS.finished ? mS.endUtc : mS.lastUtc);
    return to > from ? static_cast<uint32_t>(to - from) : 0;
}

uint32_t RaceClock::restSec() const
{
    if (mS.closedUtc < 0) {
        return 0;
    }
    const int64_t to = mS.finished ? mS.endUtc : mS.lastUtc;
    return to > mS.closedUtc ? static_cast<uint32_t>(to - mS.closedUtc) : 0;
}

uint32_t RaceClock::undoLeft() const
{
    if (mS.finished || mS.closedUtc < 0 || mS.lastUtc >= mS.undoUntil) {
        return 0;
    }
    return static_cast<uint32_t>(mS.undoUntil - mS.lastUtc);
}

uint32_t RaceClock::raceSec() const
{
    if (!mS.active || mS.lap == 0) {
        return 0;
    }
    const int64_t to = mS.finished ? mS.endUtc : mS.lastUtc;
    return to > mS.startUtc ? static_cast<uint32_t>(to - mS.startUtc) : 0;
}

} // namespace Backyard
