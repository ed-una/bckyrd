/**
 ******************************************************************************
 * @file    RaceSession.cpp
 * @brief   One race: the clock and the record kept together (see
 *          RaceSession.hpp).
 ******************************************************************************
 */

#include "RaceSession.hpp"

#include "DistanceFilter.hpp"
#include "RaceSettings.hpp"

namespace Backyard
{

RaceSession::RaceSession(RaceRecord& record) : mRecord(record)
{
    mClock.setListener(this);
}

void RaceSession::begin(int64_t startUtc, const Race::Setup& setup, int64_t nowUtc, uint16_t day, uint8_t month)
{
    mClock.start(startUtc, static_cast<uint32_t>(setup.yardMin) * 60u, nowUtc,
                 RaceSettings::lastLap(setup.raceMin, setup.yardMin));
    Record::reset(mRecord, mClock.state(), setup, day, month);
    mHeldM     = 0;
    mPromptLap = 0;
    mDirty     = true;
}

bool RaceSession::resume()
{
    if (!mRecord.clock.active || mRecord.clock.finished) {
        return false;
    }
    // The race length is in the settings the race started with.
    mClock.restore(mRecord.clock, RaceSettings::lastLap(mRecord.setup.raceMin, mRecord.setup.yardMin));
    return true;
}

void RaceSession::clear()
{
    mClock.clear();
    mRecord.clock = mClock.state();
    mDirty        = true;
}

void RaceSession::sync()
{
    mRecord.clock = mClock.state();
}

TickResult RaceSession::tick(int64_t nowUtc)
{
    const TickResult r = mClock.tick(nowUtc);
    sync();
    if (mClock.undoLeft() == 0) {
        mHeldM = 0;   // the finish stands: what was run after it doesn't count
    }
    if (r.bells > 0 || r.ended) {
        mDirty = true;
    }
    return r;
}

void RaceSession::onLapEnded(uint32_t lap, int64_t bellUtc, int64_t closedUtc, bool official)
{
    endLap(lap, bellUtc, closedUtc, official);
    // The next lap starts at this bell, unless that was the race's last.
    if (!mClock.state().finished) {
        Record::beginLap(mRecord);
    }
}

void RaceSession::endLap(uint32_t lap, int64_t endUtc, int64_t closedUtc, bool official)
{
    const int64_t  start   = mClock.bellUtc(lap - 1);
    const bool     closed  = closedUtc >= 0;
    const int64_t  runTo   = closed ? closedUtc : endUtc;
    const uint32_t runSec  = runTo > start ? static_cast<uint32_t>(runTo - start) : 0;
    const uint32_t restSec = closed && endUtc > closedUtc ? static_cast<uint32_t>(endUtc - closedUtc) : 0;
    const bool     atDist  = closed && mClock.closedBy() == CloseBy::Distance;
    const uint32_t startM  = mRecord.cur.startM;
    const uint32_t endM    = mRecord.raceM;
    const uint32_t closeM  = closed ? mRecord.cur.closeM : endM;

    Record::endLap(mRecord, runSec, restSec, closed, official, atDist);

    if (mSink) {
        LapEnd e;
        e.lap       = lap;
        e.startUtc  = start;
        e.closedUtc = closedUtc;
        e.endUtc    = endUtc;
        e.startM    = startM;
        e.closeM    = closeM;
        e.endM      = endM;
        if (mRecord.lapCount > 0) {
            e.record = mRecord.laps[mRecord.lapCount - 1];
        }
        mSink->onLapEnded(e);
    }
}

bool RaceSession::close(CloseBy by)
{
    if (!mClock.close(by)) {
        return false;
    }
    Record::finishLap(mRecord);
    mHeldM = 0;
    sync();
    mDirty = true;
    return true;
}

bool RaceSession::undo()
{
    const bool wasAuto = mClock.closedBy() == CloseBy::Distance;
    if (!mClock.undo()) {
        return false;
    }
    Record::undoFinish(mRecord);
    // It wasn't the finish: the metres since were run, and count.
    const uint32_t room = 0xFFFFFFFFu - mRecord.raceM;
    mRecord.raceM += mHeldM < room ? mHeldM : room;
    mHeldM = 0;
    if (wasAuto) {
        // The runner said "not yet": don't finish this lap at distance again.
        mRecord.autoOff = 1;
    }
    sync();
    mDirty = true;
    return true;
}

void RaceSession::finish()
{
    endRace(false);
}

bool RaceSession::endIfLeftOff(int64_t nowUtc)
{
    // Not before the start: a timed start can be most of a day away.
    if (!mClock.active() || mClock.state().finished || mClock.lap() == 0
        || nowUtc - mClock.now() < kLeftOffSec) {
        return false;
    }
    endRace(true);
    return true;
}

void RaceSession::endRace(bool caught)
{
    if (!mClock.active() || mClock.state().finished) {
        return;
    }
    const uint32_t lap       = mClock.lap();
    const int64_t  closedUtc = mClock.state().closedUtc;
    const bool     official  = !mClock.out();
    mClock.finish(caught);
    if (lap > 0) {
        endLap(lap, mClock.state().endUtc, closedUtc, official);
    }
    mHeldM = 0;
    sync();
    mDirty = true;
}

bool RaceSession::stillIn()
{
    const uint32_t outLap = mClock.outLap();
    if (!mClock.clearOut()) {
        return false;
    }
    Record::countFinished(mRecord, outLap);
    sync();
    mDirty = true;
    return true;
}

void RaceSession::addDistance(uint32_t metres)
{
    if (metres == 0) {
        return;
    }
    const Phase p = mClock.phase();
    if (p == Phase::Rest && mClock.undoLeft() > 0) {
        const uint32_t room = 0xFFFFFFFFu - mHeldM;
        mHeldM += metres < room ? metres : room;
        return;
    }
    if (p != Phase::Run) {
        return;
    }
    const uint32_t room = 0xFFFFFFFFu - mRecord.raceM;
    mRecord.raceM += metres < room ? metres : room;
}

void RaceSession::addHr(uint16_t bpm)
{
    const Phase p = mClock.phase();
    if (p != Phase::Run && p != Phase::Rest) {
        return;
    }
    Record::addHr(mRecord, bpm, p == Phase::Run);
}

bool RaceSession::autoClose()
{
    if (mClock.phase() != Phase::Run || mRecord.autoOff != 0) {
        return false;
    }
    const uint32_t loopM = mRecord.setup.loopM;
    if (loopM == 0 || lapDistM() < loopM || mClock.runSec() < DistanceFilter::earliestSec(loopM)) {
        return false;
    }
    return close(CloseBy::Distance);
}

bool RaceSession::wantsGps() const
{
    if (!mRecord.setup.gps) {
        return false;
    }
    if (mClock.phase() != Phase::Rest || mRecord.setup.gpsInRests) {
        return true;
    }
    // In a rest: on while the finish can still be undone (back to RUN), and
    // again from kGpsWakeSec before the bell.
    return mClock.undoLeft() > 0 || mClock.secLeft() <= kGpsWakeSec;
}

ChargePrompt RaceSession::chargePrompt(int soc, bool charging)
{
    if (mClock.phase() != Phase::Rest || mClock.undoLeft() > 0 || mClock.onLastLap()
        || mPromptLap == mClock.lap() || soc < 0) {
        return ChargePrompt::None;
    }
    mPromptLap = mClock.lap();
    if (charging || soc >= kChargeLowPct) {
        return ChargePrompt::None;
    }
    return soc < kChargeVeryLowPct ? ChargePrompt::VeryLow : ChargePrompt::Low;
}

uint32_t RaceSession::lapDistM() const
{
    return Record::lapDistM(mRecord, mClock.closed());
}

Race::Yard RaceSession::liveLap() const
{
    Race::Yard y;
    y.number   = static_cast<uint16_t>(mClock.lap());
    y.runSec   = mClock.runSec();
    y.restSec  = mClock.restSec();
    y.distM    = lapDistM();
    y.avgHr    = Record::lapAvgHr(mRecord);
    y.official = !mClock.out() || mClock.lap() <= mClock.outLap();
    y.closed   = mClock.closed();
    y.running  = true;
    y.timed    = true;
    return y;
}

Race::Summary RaceSession::summary() const
{
    return Record::summary(mRecord, mClock.raceSec(), mClock.out());
}

} // namespace Backyard
