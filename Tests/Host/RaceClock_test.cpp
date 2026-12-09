/**
 * @file    RaceClock_test.cpp
 * @brief   The race clock through whole races: bells, finishing a lap, undo,
 *          OUT, the warnings, a timed start, and a clock that moves.
 */

#include <gtest/gtest.h>

#include <vector>

#include "RaceClock.hpp"

namespace {

using namespace Backyard;

constexpr int64_t kT0 = 1764900000;   // a race start, UTC

struct Ended {
    uint32_t lap;
    int64_t  bell;
    int64_t  closed;
    bool     official;
};

/// Records what the clock tells it.
struct Recorder : IClockListener {
    std::vector<Ended> laps;
    int                starts = 0;
    void onLapEnded(uint32_t lap, int64_t bell, int64_t closed, bool official) override
    {
        laps.push_back({ lap, bell, closed, official });
    }
    void onStarted(int64_t) override { ++starts; }
};

struct Race : ::testing::Test {
    RaceClock clock;
    Recorder  rec;
    void SetUp() override { clock.setListener(&rec); }

    /// Start now with laps of @p yardSec.
    TickResult startNow(uint32_t yardSec)
    {
        clock.start(kT0, yardSec, kT0);
        return clock.tick(kT0);
    }
    /// Tick every second from the clock's time to @p to; the warnings seen.
    std::vector<TickResult> run(int64_t to)
    {
        std::vector<TickResult> seen;
        for (int64_t t = clock.now() + 1; t <= to; ++t) {
            const TickResult r = clock.tick(t);
            if (r.warning != Warning::None || r.out || r.bells > 0) {
                seen.push_back(r);
            }
        }
        return seen;
    }
};

TEST_F(Race, StartNowIsTheFirstBell)
{
    const TickResult r = startNow(3600);
    EXPECT_EQ(r.bells, 1u);
    EXPECT_EQ(r.warning, Warning::Go);
    EXPECT_EQ(rec.starts, 1);
    EXPECT_EQ(clock.lap(), 1u);
    EXPECT_EQ(clock.phase(), Phase::Run);
    EXPECT_EQ(clock.secLeft(), 3600u);
}

TEST_F(Race, FinishRestAndTheNextBell)
{
    startNow(3600);
    run(kT0 + 52 * 60 + 10);
    ASSERT_TRUE(clock.close(CloseBy::Button));
    EXPECT_EQ(clock.phase(), Phase::Rest);
    EXPECT_EQ(clock.runSec(), 52u * 60 + 10);
    EXPECT_EQ(clock.undoLeft(), kUndoSec);
    run(kT0 + 3599);
    EXPECT_EQ(clock.restSec(), 3599u - (52 * 60 + 10));
    const TickResult bell = clock.tick(kT0 + 3600);
    EXPECT_EQ(bell.warning, Warning::Go);
    EXPECT_FALSE(bell.out);
    ASSERT_EQ(rec.laps.size(), 1u);
    EXPECT_EQ(rec.laps[0].lap, 1u);
    EXPECT_EQ(rec.laps[0].closed, kT0 + 52 * 60 + 10);
    EXPECT_TRUE(rec.laps[0].official);
    EXPECT_EQ(clock.lap(), 2u);
    EXPECT_EQ(clock.phase(), Phase::Run);
}

TEST_F(Race, AFortyHourRaceRingsEveryBellOnTheHour)
{
    startNow(3600);
    for (uint32_t lap = 1; lap <= 40; ++lap) {
        // Each lap finished after 50 minutes.
        run(clock.bellUtc(lap - 1) + 50 * 60);
        ASSERT_TRUE(clock.close(CloseBy::Button)) << lap;
        run(clock.bellUtc(lap));
    }
    ASSERT_EQ(rec.laps.size(), 40u);
    for (uint32_t i = 0; i < 40; ++i) {
        EXPECT_EQ(rec.laps[i].bell, kT0 + static_cast<int64_t>(i + 1) * 3600) << "bell " << i + 1;
        EXPECT_TRUE(rec.laps[i].official);
    }
    EXPECT_FALSE(clock.out());
    EXPECT_EQ(clock.lap(), 41u);
    EXPECT_EQ(clock.raceSec(), 40u * 3600u);
}

TEST_F(Race, AMissedBellIsOutAndTheLapsCarryOnUnofficial)
{
    startNow(3600);
    run(kT0 + 3000);
    clock.close(CloseBy::Button);
    run(kT0 + 3600);
    // Lap 2 is not finished by its bell.
    std::vector<TickResult> seen = run(kT0 + 7200);
    ASSERT_FALSE(seen.empty());
    EXPECT_TRUE(seen.back().out);
    EXPECT_EQ(seen.back().warning, Warning::Go);
    EXPECT_TRUE(clock.out());
    EXPECT_EQ(clock.outLap(), 2u);
    EXPECT_EQ(rec.laps[1].closed, -1);
    EXPECT_TRUE(rec.laps[1].official) << "it ran before OUT";

    // Keep going: lap 3 started at that bell, unofficial.
    EXPECT_EQ(clock.lap(), 3u);
    EXPECT_EQ(clock.phase(), Phase::Run);
    run(kT0 + 7200 + 3300);
    EXPECT_TRUE(clock.close(CloseBy::Button));
    // A second missed bell is not a second OUT.
    run(kT0 + 4 * 3600);
    seen = run(kT0 + 5 * 3600);
    ASSERT_FALSE(seen.empty());
    EXPECT_FALSE(seen.back().out);
    EXPECT_FALSE(rec.laps[2].official);
    EXPECT_EQ(clock.outLap(), 2u);
}

TEST_F(Race, UndoWithinTenSeconds)
{
    startNow(3600);
    run(kT0 + 1000);
    ASSERT_TRUE(clock.close(CloseBy::Button));
    run(kT0 + 1009);
    EXPECT_EQ(clock.undoLeft(), 1u);
    EXPECT_TRUE(clock.undo());
    EXPECT_EQ(clock.phase(), Phase::Run);
    // And after ten seconds it can't.
    run(kT0 + 1100);
    ASSERT_TRUE(clock.close(CloseBy::Button));
    run(kT0 + 1110);
    EXPECT_EQ(clock.undoLeft(), 0u);
    EXPECT_FALSE(clock.undo());
    EXPECT_EQ(clock.phase(), Phase::Rest);
}

TEST_F(Race, UndoRightAtABellIsTooLate)
{
    startNow(3600);
    run(kT0 + 3595);
    ASSERT_TRUE(clock.close(CloseBy::Button));
    EXPECT_EQ(clock.undoLeft(), 5u) << "the undo stops at the bell";
    clock.tick(kT0 + 3600);
    EXPECT_FALSE(clock.undo()) << "never across a bell";
    EXPECT_EQ(rec.laps.back().closed, kT0 + 3595) << "lap 1 stays finished";
    EXPECT_FALSE(clock.out());
    EXPECT_EQ(clock.phase(), Phase::Run);
}

TEST_F(Race, ALapFinishedInItsLastSecondCounts)
{
    startNow(3600);
    run(kT0 + 3599);
    ASSERT_TRUE(clock.close(CloseBy::Button));
    EXPECT_EQ(clock.secLeft(), 1u);
    const TickResult bell = clock.tick(kT0 + 3600);
    EXPECT_FALSE(bell.out);
    EXPECT_EQ(rec.laps[0].closed, kT0 + 3599);
    EXPECT_FALSE(clock.out());
}

TEST_F(Race, APressAtTheBellDoesNotFinishTheNewLap)
{
    startNow(3600);
    run(kT0 + 3600);
    EXPECT_TRUE(clock.out());
    EXPECT_FALSE(clock.close(CloseBy::Button)) << "lap 2 is 0 s old";
    run(kT0 + 3600 + kMinRunSec);
    EXPECT_TRUE(clock.close(CloseBy::Button));
}

TEST_F(Race, TheWarningsInARestAndInARun)
{
    startNow(3600);
    std::vector<TickResult> seen = run(kT0 + 3600);
    // In the run: 5 min, 1 min, 10 to 1, then GO and OUT at the bell.
    ASSERT_EQ(seen.size(), 13u);
    EXPECT_EQ(seen[0].warning, Warning::FiveMin);
    EXPECT_EQ(seen[1].warning, Warning::OneMin);
    for (uint32_t i = 0; i < 10; ++i) {
        EXPECT_EQ(seen[2 + i].warning, Warning::Countdown);
        EXPECT_EQ(seen[2 + i].countdown, 10u - i);
    }
    EXPECT_EQ(seen[12].warning, Warning::Go);
}

TEST_F(Race, ThreeMinuteLapsHaveNoFiveMinuteWarning)
{
    startNow(180);
    run(kT0 + 100);
    clock.close(CloseBy::Button);
    std::vector<TickResult> seen = run(kT0 + 180);
    ASSERT_EQ(seen.size(), 12u);
    EXPECT_EQ(seen[0].warning, Warning::OneMin);
    EXPECT_EQ(seen[1].warning, Warning::Countdown);
    EXPECT_EQ(seen[11].warning, Warning::Go);
    EXPECT_FALSE(seen[11].out);
    // Three laps of three minutes, all on time.
    for (uint32_t lap = 2; lap <= 4; ++lap) {
        run(clock.bellUtc(lap - 1) + 150);
        ASSERT_TRUE(clock.close(CloseBy::Button));
    }
    run(clock.bellUtc(4));
    EXPECT_EQ(rec.laps.size(), 4u);
    EXPECT_FALSE(clock.out());
}

TEST_F(Race, ATimedStartWaitsWithTheSameWarnings)
{
    clock.start(kT0 + 600, 3600, kT0);
    clock.tick(kT0);
    EXPECT_EQ(clock.phase(), Phase::Waiting);
    EXPECT_EQ(clock.secLeft(), 600u);
    EXPECT_EQ(clock.raceSec(), 0u);
    std::vector<TickResult> seen = run(kT0 + 600);
    ASSERT_EQ(seen.size(), 13u);
    EXPECT_EQ(seen[0].warning, Warning::FiveMin);
    EXPECT_EQ(seen[1].warning, Warning::OneMin);
    EXPECT_EQ(seen[12].warning, Warning::Go);
    EXPECT_EQ(rec.starts, 1);
    EXPECT_TRUE(rec.laps.empty());
    EXPECT_EQ(clock.phase(), Phase::Run);
    EXPECT_EQ(clock.secLeft(), 3600u);
}

TEST_F(Race, TheClockNeverGoesBack)
{
    startNow(3600);
    run(kT0 + 3590);
    // The watch's clock is set back an hour: nothing rings again.
    TickResult r = clock.tick(kT0 + 3590 - 3600);
    EXPECT_EQ(r.bells, 0u);
    EXPECT_EQ(r.warning, Warning::None);
    EXPECT_EQ(clock.now(), kT0 + 3590);
    EXPECT_EQ(rec.starts, 1);
    // And on: the bell rings once, on time.
    run(kT0 + 3600);
    EXPECT_EQ(rec.laps.size(), 1u);
}

TEST_F(Race, AJumpForwardRingsEveryBellItPassesInOrder)
{
    startNow(3600);
    run(kT0 + 3000);
    clock.close(CloseBy::Button);
    // Off for three hours: bell 1 (lap 1 finished), bell 2 and 3 (laps open).
    const TickResult r = clock.tick(kT0 + 3 * 3600 + 120);
    EXPECT_EQ(r.bells, 3u);
    EXPECT_TRUE(r.out);
    EXPECT_EQ(r.warning, Warning::None) << "no GO for a bell two minutes ago";
    ASSERT_EQ(rec.laps.size(), 3u);
    EXPECT_GE(rec.laps[0].closed, 0);
    EXPECT_EQ(rec.laps[1].closed, -1);
    EXPECT_TRUE(rec.laps[1].official);
    EXPECT_FALSE(rec.laps[2].official);
    EXPECT_EQ(clock.outLap(), 2u);
}

TEST_F(Race, FinishInRestAndInARun)
{
    startNow(3600);
    run(kT0 + 2000);
    clock.close(CloseBy::Button);
    run(kT0 + 2500);
    clock.finish();
    EXPECT_EQ(clock.phase(), Phase::Finished);
    EXPECT_EQ(clock.runSec(), 2000u);
    EXPECT_EQ(clock.restSec(), 500u);
    EXPECT_EQ(clock.raceSec(), 2500u);
    // After the end nothing moves.
    EXPECT_EQ(clock.tick(kT0 + 9000).bells, 0u);
    EXPECT_FALSE(clock.close(CloseBy::Button));
    EXPECT_EQ(clock.raceSec(), 2500u);
}

TEST_F(Race, RestoredStateCarriesOn)
{
    startNow(3600);
    run(kT0 + 1800);
    const ClockState saved = clock.state();

    RaceClock again;
    Recorder  rec2;
    again.setListener(&rec2);
    again.restore(saved);
    again.tick(kT0 + 3000);
    EXPECT_EQ(again.lap(), 1u);
    EXPECT_EQ(again.secLeft(), 600u);
    EXPECT_TRUE(again.close(CloseBy::Button));
}

// -- Race length: the race ends with its last lap ---------------------------------

struct Length : Race {
    /// Start now: @p laps laps of @p yardSec.
    void startLength(uint32_t yardSec, uint32_t laps)
    {
        clock.start(kT0, yardSec, kT0, laps);
        clock.tick(kT0);
    }
    /// Finish each lap from the one in progress up to @p last, @p early
    /// seconds before its bell, and carry on to the next bell. The last one
    /// is finished but not run on.
    void finishLapsTo(uint32_t last, uint32_t early)
    {
        while (clock.lap() <= last) {
            const uint32_t lap = clock.lap();
            run(clock.bellUtc(lap) - early);
            ASSERT_TRUE(clock.close(CloseBy::Button)) << "lap " << lap;
            if (lap == last) {
                return;
            }
            run(clock.bellUtc(lap));
        }
    }
};

TEST_F(Length, TwentyFourLapsOfSixtyMinutesFinishing)
{
    startLength(3600, 24);
    EXPECT_EQ(clock.lastLap(), 24u);
    finishLapsTo(24, 10 * 60);   // every lap in 50 minutes
    const int64_t finish = kT0 + 23 * 3600 + 50 * 60;
    EXPECT_EQ(clock.now(), finish);
    EXPECT_EQ(clock.phase(), Phase::Rest);
    EXPECT_EQ(clock.undoLeft(), kUndoSec) << "Undo as usual";

    // The Undo runs out: the race is complete, at the finish.
    std::vector<TickResult> seen = run(finish + kUndoSec - 1);
    EXPECT_TRUE(seen.empty()) << "no warnings while the last lap's Undo lasts";
    EXPECT_FALSE(clock.state().finished);
    const TickResult r = clock.tick(finish + kUndoSec);
    EXPECT_TRUE(r.ended);
    EXPECT_FALSE(r.out);
    EXPECT_EQ(r.bells, 0u) << "no bell after the last lap";
    EXPECT_EQ(r.warning, Warning::None);
    EXPECT_EQ(clock.phase(), Phase::Finished);
    EXPECT_FALSE(clock.out());
    EXPECT_EQ(clock.lap(), 24u);
    EXPECT_EQ(clock.state().endUtc, finish) << "the race ends at the finish, not at the end of the Undo";
    EXPECT_EQ(clock.raceSec(), 23u * 3600 + 50 * 60);
    EXPECT_EQ(clock.restSec(), 0u) << "no rest after the last lap";

    ASSERT_EQ(rec.laps.size(), 24u);
    for (const Ended& e : rec.laps) {
        EXPECT_TRUE(e.official);
        EXPECT_GE(e.closed, 0);
    }
    EXPECT_EQ(rec.laps.back().lap, 24u);
    EXPECT_EQ(rec.laps.back().bell, finish) << "the last lap ends at its finish";
    EXPECT_EQ(rec.laps.back().closed, finish);

    // Nothing after it: no lap 25, no bell at 24 hours.
    EXPECT_TRUE(run(kT0 + 26 * 3600).empty());
    EXPECT_EQ(rec.laps.size(), 24u);
    EXPECT_FALSE(clock.close(CloseBy::Button));
}

TEST_F(Length, TheEndIsWorkedOutFromTheStart)
{
    startLength(3600, 24);
    EXPECT_EQ(clock.bellUtc(24), kT0 + 24 * 3600) << "start + race length";
    // Bells a long way apart in one tick (the watch busy): still exact.
    clock.tick(kT0 + 23 * 3600 + 30);
    EXPECT_EQ(clock.lap(), 24u);
    EXPECT_EQ(clock.nextBellUtc(), kT0 + 24 * 3600);
}

TEST_F(Length, TheLastLapClosedInItsLastSecond)
{
    startLength(3600, 24);
    finishLapsTo(24, 1);
    const int64_t bell = kT0 + 24 * 3600;
    EXPECT_EQ(clock.now(), bell - 1);
    EXPECT_EQ(clock.undoLeft(), 1u) << "the Undo never runs past the bell";
    const TickResult r = clock.tick(bell);
    EXPECT_TRUE(r.ended);
    EXPECT_FALSE(r.out) << "finished in time: not OUT";
    EXPECT_FALSE(clock.out());
    EXPECT_EQ(clock.state().endUtc, bell - 1);
    EXPECT_EQ(clock.raceSec(), 24u * 3600 - 1);
    EXPECT_EQ(rec.laps.back().closed, bell - 1);
}

TEST_F(Length, UndoOfTheLastLapWithinTenSeconds)
{
    startLength(3600, 24);
    finishLapsTo(24, 10 * 60);
    const int64_t finish = clock.now();
    run(finish + 5);
    ASSERT_TRUE(clock.undo());
    EXPECT_EQ(clock.phase(), Phase::Run);
    EXPECT_EQ(clock.lap(), 24u) << "still on lap 24, running";

    // Past where the Undo would have ended: still running.
    run(finish + 60);
    EXPECT_FALSE(clock.state().finished);
    EXPECT_EQ(clock.phase(), Phase::Run);
    // And it can be finished again.
    ASSERT_TRUE(clock.close(CloseBy::Button));
    const TickResult r = clock.tick(finish + 60 + kUndoSec);
    EXPECT_TRUE(r.ended);
    EXPECT_EQ(clock.state().endUtc, finish + 60);
}

TEST_F(Length, TheLastLapMissedIsOutAndTheEnd)
{
    startLength(3600, 24);
    finishLapsTo(23, 10 * 60);
    run(kT0 + 23 * 3600);   // lap 24 starts, and is not finished
    EXPECT_EQ(clock.lap(), 24u);
    std::vector<TickResult> seen = run(kT0 + 24 * 3600);
    ASSERT_FALSE(seen.empty());
    const TickResult& r = seen.back();
    EXPECT_TRUE(r.out);
    EXPECT_TRUE(r.ended);
    EXPECT_EQ(r.warning, Warning::None) << "no GO: no lap 25";
    EXPECT_EQ(clock.phase(), Phase::Finished);
    EXPECT_EQ(clock.outLap(), 24u);
    EXPECT_EQ(clock.lap(), 24u);
    EXPECT_EQ(clock.state().endUtc, kT0 + 24 * 3600);
    EXPECT_EQ(clock.raceSec(), 24u * 3600);
    ASSERT_EQ(rec.laps.size(), 24u);
    EXPECT_EQ(rec.laps.back().closed, -1);
    EXPECT_TRUE(rec.laps.back().official) << "it ran before any OUT";
    EXPECT_TRUE(run(kT0 + 25 * 3600).empty());
}

TEST_F(Length, WarningsBeforeTheEndBellAsBefore)
{
    startLength(3600, 24);
    finishLapsTo(23, 10 * 60);
    run(kT0 + 23 * 3600);
    std::vector<TickResult> seen = run(kT0 + 24 * 3600 - 1);
    std::vector<Warning> got;
    for (const TickResult& r : seen) {
        got.push_back(r.warning);
    }
    std::vector<Warning> want = { Warning::FiveMin, Warning::OneMin };
    for (int i = 0; i < 10; ++i) {
        want.push_back(Warning::Countdown);
    }
    EXPECT_EQ(got, want);
}

TEST_F(Length, NoWarningsOnceTheLastLapIsFinished)
{
    // Finished 5 min 5 s before the end bell: the 5 minute warning would
    // come during its Undo.
    startLength(3600, 24);
    finishLapsTo(24, 5 * 60 + 5);
    std::vector<TickResult> seen = run(clock.now() + kUndoSec - 1);
    EXPECT_TRUE(seen.empty());
    EXPECT_TRUE(clock.tick(clock.now() + 1).ended);
}

TEST_F(Length, OutOnLapTenThenUnofficialToTheEnd)
{
    startLength(3600, 24);
    finishLapsTo(9, 10 * 60);
    run(kT0 + 9 * 3600);
    std::vector<TickResult> seen = run(kT0 + 10 * 3600);   // lap 10 missed
    ASSERT_FALSE(seen.empty());
    EXPECT_TRUE(seen.back().out);
    EXPECT_FALSE(seen.back().ended);
    EXPECT_EQ(clock.outLap(), 10u);

    // On unofficially, bell to bell, to the end.
    seen = run(kT0 + 24 * 3600);
    ASSERT_FALSE(seen.empty());
    const TickResult& r = seen.back();
    EXPECT_TRUE(r.ended);
    EXPECT_FALSE(r.out) << "OUT once only";
    EXPECT_EQ(clock.phase(), Phase::Finished);
    EXPECT_EQ(clock.state().endUtc, kT0 + 24 * 3600) << "at race end time";
    ASSERT_EQ(rec.laps.size(), 24u);
    EXPECT_FALSE(rec.laps.back().official);
    for (const TickResult& t : seen) {
        EXPECT_FALSE(t.out);
    }
}

TEST_F(Length, AnUnofficialLastLapFinishedEndsWithItsUndo)
{
    startLength(3600, 24);
    finishLapsTo(9, 10 * 60);
    run(kT0 + 10 * 3600);   // OUT on lap 10
    run(kT0 + 23 * 3600 + 40 * 60);
    ASSERT_TRUE(clock.close(CloseBy::Button));
    const TickResult r = clock.tick(clock.now() + kUndoSec);
    EXPECT_TRUE(r.ended);
    EXPECT_TRUE(clock.out());
    EXPECT_EQ(clock.state().endUtc, kT0 + 23 * 3600 + 40 * 60);
}

TEST_F(Length, NoLimitRunsOnPastTwentyFourHours)
{
    startNow(3600);
    EXPECT_EQ(clock.lastLap(), 0u);
    for (uint32_t lap = 1; lap <= 30; ++lap) {
        run(clock.bellUtc(lap) - 600);
        ASSERT_TRUE(clock.close(CloseBy::Button));
        for (const TickResult& r : run(clock.bellUtc(lap) + 15)) {
            EXPECT_FALSE(r.ended);
        }
    }
    EXPECT_EQ(clock.lap(), 31u);
    EXPECT_EQ(clock.phase(), Phase::Run);
    EXPECT_FALSE(clock.state().finished);
}

TEST_F(Length, TheNineMinuteTestRace)
{
    // The test build: three laps of 3 minutes.
    startLength(180, 3);
    finishLapsTo(3, 60);
    EXPECT_EQ(clock.now(), kT0 + 8 * 60);
    const TickResult r = clock.tick(kT0 + 8 * 60 + kUndoSec);
    EXPECT_TRUE(r.ended);
    EXPECT_EQ(clock.raceSec(), 8u * 60);
    ASSERT_EQ(rec.laps.size(), 3u);
    EXPECT_TRUE(run(kT0 + 20 * 60).empty());
}

TEST_F(Length, RestoredCarriesTheLastLap)
{
    startLength(3600, 6);
    finishLapsTo(5, 10 * 60);
    run(kT0 + 5 * 3600 + 100);   // lap 6, not finished
    const ClockState saved = clock.state();

    RaceClock again;
    again.restore(saved, 6);
    EXPECT_EQ(again.lastLap(), 6u);
    const TickResult r = again.tick(kT0 + 6 * 3600 + 5);
    EXPECT_TRUE(r.ended);
    EXPECT_TRUE(r.out);
    EXPECT_EQ(again.state().endUtc, kT0 + 6 * 3600);
}

// -- RaceTime: a steady time, whatever the watch's clock does ---------------------

TEST(RaceTime, FollowsTheCounterNotTheClock)
{
    RaceTime t;
    t.anchor(kT0, 5000);
    EXPECT_EQ(t.now(5000), kT0);
    EXPECT_EQ(t.now(5999), kT0);
    EXPECT_EQ(t.now(6000), kT0 + 1);
    EXPECT_EQ(t.now(5000 + 40u * 3600u * 1000u), kT0 + 40 * 3600);
    // The counter wraps at 2^32 ms; a race goes across it.
    RaceTime w;
    w.anchor(kT0, 0xFFFFF000u);
    EXPECT_EQ(w.now(0x00001000u), kT0 + 8);
}

TEST(RaceTime, IgnoresAClockChangeButFollowsSmallDrift)
{
    RaceTime t;
    t.anchor(kT0, 0);
    // The clock is set an hour on: ignored.
    EXPECT_FALSE(t.sync(kT0 + 100 + 3600, 100000));
    EXPECT_EQ(t.now(100000), kT0 + 100);
    // GPS puts the clock 2 s right: followed.
    EXPECT_TRUE(t.sync(kT0 + 102, 100000));
    EXPECT_EQ(t.now(100000), kT0 + 102);
}

TEST(RaceTime, AClockChangeMidRaceNeitherSkipsNorRepeatsABell)
{
    RaceClock clock;
    Recorder  rec;
    clock.setListener(&rec);
    RaceTime time;
    time.anchor(kT0, 0);
    clock.start(kT0, 3600, kT0);
    uint32_t ms = 0;
    int64_t  wall = kT0;
    for (int s = 0; s <= 3 * 3600; ++s, ms += 1000, ++wall) {
        if (s == 1800) {
            wall -= 3600;   // set back an hour
        }
        if (s == 5400) {
            wall += 7200;   // then two on
        }
        time.sync(wall, ms);
        clock.tick(time.now(ms));
        if (clock.phase() == Phase::Run && clock.runSec() == 3000) {
            clock.close(CloseBy::Button);
        }
    }
    ASSERT_EQ(rec.laps.size(), 3u);
    for (uint32_t i = 0; i < 3; ++i) {
        EXPECT_EQ(rec.laps[i].bell, kT0 + static_cast<int64_t>(i + 1) * 3600);
        EXPECT_GE(rec.laps[i].closed, 0);
    }
}

// -- rc3 ---------------------------------------------------------------------------

TEST(StartNow, SnapsToTheNearestMinute)
{
    const int64_t m = 1796482800;   // 15:00:00 UTC
    EXPECT_EQ(snapToMinute(m), m);
    EXPECT_EQ(snapToMinute(m + 10), m) << "pressed at 15:00:10, the race started at 15:00:00";
    EXPECT_EQ(snapToMinute(m + 29), m);
    EXPECT_EQ(snapToMinute(m + 30), m + 60);
    EXPECT_EQ(snapToMinute(m + 50), m + 60) << "15:00:50 starts at 15:01:00";
    EXPECT_EQ(snapToMinute(m - 1), m);
}

TEST_F(Race, StartNowRoundedBackStillGivesGo)
{
    const int64_t m = 1796482800;
    clock.start(snapToMinute(m + 29), 3600, m + 29);
    const TickResult r = clock.tick(m + 29);
    EXPECT_EQ(r.warning, Warning::Go);
    EXPECT_EQ(clock.phase(), Phase::Run);
    EXPECT_EQ(clock.runSec(), 29u);
    EXPECT_EQ(clock.nextBellUtc(), m + 3600) << "the bells are on the minute";
}

TEST_F(Race, StartNowRoundedOnCountsDown)
{
    const int64_t m = 1796482800;
    clock.start(snapToMinute(m + 50), 3600, m + 50);
    clock.tick(m + 50);
    EXPECT_EQ(clock.phase(), Phase::Waiting);
    EXPECT_EQ(clock.secLeft(), 10u);
    const TickResult r = clock.tick(m + 51);
    EXPECT_EQ(r.warning, Warning::Countdown);
    EXPECT_EQ(r.countdown, 9u);
    EXPECT_EQ(clock.tick(m + 60).warning, Warning::Go);
}

TEST_F(Race, ALateLapBellStillGivesNoGo)
{
    startNow(3600);
    run(kT0 + 3000);
    clock.close(CloseBy::Button);
    const TickResult r = clock.tick(kT0 + 3600 + 20);
    EXPECT_EQ(r.bells, 1u);
    EXPECT_EQ(r.warning, Warning::None) << "only the start's GO may be up to 30 s late";
}

TEST_F(Race, EndingCaughtPutsAnOpenOfficialLapOut)
{
    startNow(3600);
    run(kT0 + 3000);
    clock.close(CloseBy::Button);
    run(kT0 + 3600 + 600);
    clock.finish(true);
    EXPECT_TRUE(clock.out());
    EXPECT_EQ(clock.outLap(), 2u);
    EXPECT_EQ(clock.raceSec(), 4200u);
}

TEST_F(Race, EndingCaughtInARestIsNotOut)
{
    startNow(3600);
    run(kT0 + 3000);
    clock.close(CloseBy::Button);
    run(kT0 + 3100);
    clock.finish(true);
    EXPECT_FALSE(clock.out());
}

TEST_F(Race, ClearingAnOut)
{
    startNow(3600);
    EXPECT_FALSE(clock.clearOut()) << "not OUT";
    run(kT0 + 3600 + 60);
    ASSERT_TRUE(clock.out());
    EXPECT_TRUE(clock.clearOut());
    EXPECT_FALSE(clock.out());
    // The next lap missed is OUT again.
    const TickResult r = clock.tick(kT0 + 7200);
    EXPECT_TRUE(r.out);
    EXPECT_EQ(clock.outLap(), 2u);
    clock.finish();
    EXPECT_FALSE(clock.clearOut()) << "not once the race is over";
}

} // namespace
