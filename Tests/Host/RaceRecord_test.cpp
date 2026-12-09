/**
 * @file    RaceRecord_test.cpp
 * @brief   A race's laps, totals and lap list pages, and the race state file:
 *          saving, a power cut in the middle of a save, and picking the race
 *          up again after a restart, mid-lap or after a bell rang while the
 *          watch was off.
 */

#include <gtest/gtest.h>

#include <cmath>
#include <memory>
#include <string>
#include <vector>

#include "DistanceFilter.hpp"
#include "KernelTestDoubles.hpp"
#include "RaceRecord.hpp"
#include "RaceSession.hpp"
#include "SafeFile.hpp"

namespace {

using namespace Backyard;
using SDK::TestSupport::KernelFixture;

constexpr int64_t kT0   = 1764900000;
constexpr char    kPath[] = "race.bin";

/// The record is about 5 KB: static, as in the service.
RaceRecord gRecord;
RaceRecord gLoaded;

struct Laps : IRaceSink {
    std::vector<LapEnd> ended;
    void onLapEnded(const LapEnd& lap) override { ended.push_back(lap); }
};

Race::Setup setup(uint16_t min, uint32_t loopM = 6706)
{
    Race::Setup s;
    s.yardMin = min;
    s.loopM   = loopM;
    return s;
}

struct RaceRun : ::testing::Test {
    RaceSession race { gRecord };
    Laps        laps;
    int64_t     now = kT0;

    void SetUp() override { race.setSink(&laps); }

    void start(uint16_t min, uint32_t loopM = 6706)
    {
        race.begin(kT0, setup(min, loopM), kT0, 5, 12);
        race.tick(kT0);
        now = kT0;
    }
    /// Run on to @p to, a second at a time, at @p mps metres a second and a
    /// heart rate of @p hr. Each second's metres and heart rate belong to the
    /// phase that second was in, so they go in before the tick.
    void runTo(int64_t to, uint32_t mps = 0, uint16_t hr = 0)
    {
        while (now < to) {
            ++now;
            race.addDistance(mps);
            race.addHr(hr);
            race.tick(now);
        }
    }
};

TEST_F(RaceRun, LapsAndTotals)
{
    start(60);
    runTo(kT0 + 3000, 2, 150);          // lap 1: 50 min, 6000 m
    ASSERT_TRUE(race.close(CloseBy::Button));
    runTo(kT0 + 3600, 0, 100);          // rest: standing; HR counts for the race only
    runTo(kT0 + 3600 + 2700, 2, 160);   // lap 2: 45 min
    ASSERT_TRUE(race.close(CloseBy::Button));
    runTo(kT0 + 7200);

    const RaceRecord& r = race.record();
    ASSERT_EQ(r.lapCount, 2);
    EXPECT_EQ(r.laps[0].runSec, 3000u);
    EXPECT_EQ(r.laps[0].restSec, 600u);
    EXPECT_EQ(r.laps[0].distM, 6000u);
    EXPECT_EQ(r.laps[0].avgHr, 150);
    EXPECT_EQ(r.laps[1].runSec, 2700u);
    EXPECT_EQ(r.laps[1].distM, 5400u);
    EXPECT_EQ(r.laps[1].avgHr, 160);

    const Race::Summary s = race.summary();
    EXPECT_EQ(s.yards, 2);
    EXPECT_EQ(s.extra, 0);
    EXPECT_FALSE(s.out);
    EXPECT_EQ(s.totalM, 11400u);
    EXPECT_EQ(s.bestSec, 2700u);
    EXPECT_EQ(s.avgSec, 2850u);
    EXPECT_EQ(s.totalSec, 7200u);
    EXPECT_EQ(s.day, 5);
    EXPECT_EQ(s.month, 12);

    ASSERT_EQ(laps.ended.size(), 2u);
    EXPECT_EQ(laps.ended[0].startUtc, kT0);
    EXPECT_EQ(laps.ended[0].closedUtc, kT0 + 3000);
    EXPECT_EQ(laps.ended[0].endUtc, kT0 + 3600);
    EXPECT_EQ(laps.ended[1].startUtc, kT0 + 3600);
    // The race metres at each lap's bell, finish and end, for the FIT laps.
    EXPECT_EQ(laps.ended[0].startM, 0u);
    EXPECT_EQ(laps.ended[0].closeM, 6000u);
    EXPECT_EQ(laps.ended[0].endM, 6000u);
    EXPECT_EQ(laps.ended[1].startM, 6000u);
    EXPECT_EQ(laps.ended[1].closeM, 11400u);
    EXPECT_EQ(laps.ended[1].endM, 11400u);
}

TEST_F(RaceRun, OnlyTheMetresRunCount)
{
    // rc2 counted GPS metres in the rests too: walking about and GPS wander
    // between laps went into the TOTAL.
    start(60);
    runTo(kT0 + 3000, 2);               // 6000 m
    ASSERT_TRUE(race.close(CloseBy::Button));
    runTo(kT0 + 3600, 1);               // walking about in the rest: 600 m, not counted
    ASSERT_EQ(laps.ended.size(), 1u);
    EXPECT_EQ(laps.ended[0].closeM, 6000u);
    EXPECT_EQ(laps.ended[0].endM, 6000u) << "the FIT rest lap has no distance";
    EXPECT_EQ(race.record().laps[0].distM, 6000u);
    EXPECT_EQ(race.summary().totalM, 6000u);

    // A lap the bell caught: no finish, so closeM is endM.
    runTo(kT0 + 7200, 1);
    ASSERT_EQ(laps.ended.size(), 2u);
    EXPECT_EQ(laps.ended[1].startM, 6000u);
    EXPECT_EQ(laps.ended[1].closeM, laps.ended[1].endM);
    EXPECT_EQ(race.summary().totalM, 9600u) << "the total is the laps added up";
}

TEST_F(RaceRun, MetresInTheUndoAreDroppedWhenTheFinishStands)
{
    start(60);
    runTo(kT0 + 1000, 2);
    ASSERT_TRUE(race.close(CloseBy::Button));
    runTo(kT0 + 1000 + kUndoSec + 50, 2);   // the Undo runs out
    EXPECT_FALSE(race.undo());
    EXPECT_EQ(race.lapDistM(), 2000u);
    EXPECT_EQ(race.record().raceM, 2000u);
}

TEST_F(RaceRun, StandingStillInARestAddsNothing)
{
    // 30 minutes of GPS wander in one spot, 5 to 15 m about, through the
    // distance filter as in the service: the filter sees steps, the race
    // counts none of them.
    start(60);
    runTo(kT0 + 1800, 2);
    ASSERT_TRUE(race.close(CloseBy::Button));
    const uint32_t before = race.summary().totalM;

    DistanceFilter f;
    const double   lat0 = 55.94308, lon0 = -3.20177;
    double         seen = 0.0;
    for (int s = 1; s <= 1790; ++s) {
        // A slow drift around the spot, with a 1 to 15 m swing.
        const double r  = 5.0 + 10.0 * ((s * 37) % 100) / 100.0;
        const double a  = s * 0.7;
        const double dn = r * std::cos(a) / 111320.0;
        const double de = r * std::sin(a) / (111320.0 * std::cos(lat0 * 3.14159265358979 / 180.0));
        seen += f.add(lat0 + dn, lon0 + de, static_cast<uint32_t>(s) * 1000u);
        ++now;
        race.addDistance(static_cast<uint32_t>(seen));
        seen -= static_cast<uint32_t>(seen);
        race.tick(now);
    }
    EXPECT_GT(f.totalM(), 1000u) << "the wander is there to be filtered";
    EXPECT_EQ(race.summary().totalM, before);
    EXPECT_EQ(race.lapDistM(), 3600u);
}

TEST_F(RaceRun, ADistancePastSixtyFiveKilometres)
{
    // Twelve 20-minute laps of 6 km: 72 km, kept in 32 bits.
    start(20, 6000);
    for (uint32_t lap = 1; lap <= 12; ++lap) {
        runTo(race.clock().bellUtc(lap - 1) + 1000, 6);
        ASSERT_TRUE(race.close(CloseBy::Button));
        runTo(race.clock().bellUtc(lap));
    }
    EXPECT_EQ(race.summary().totalM, 72000u);
    EXPECT_EQ(race.record().laps[11].distM, 6000u);
}

TEST_F(RaceRun, TheLapListPages)
{
    start(60);
    runTo(kT0 + 3000, 2);
    race.close(CloseBy::Button);
    runTo(kT0 + 3600 + 600, 2, 140);

    const RaceRecord& r = race.record();
    EXPECT_EQ(Record::pageCount(r, true), 2);
    const Race::Yard live = race.liveLap();
    EXPECT_EQ(live.number, 2);
    EXPECT_TRUE(live.running);
    EXPECT_FALSE(live.closed);
    EXPECT_EQ(live.runSec, 600u);
    EXPECT_EQ(live.distM, 1200u);
    EXPECT_EQ(live.avgHr, 140);

    const Race::Yard first = Record::page(r, 0, live);
    EXPECT_EQ(first.number, 1);
    EXPECT_TRUE(first.closed);
    EXPECT_TRUE(first.official);
    EXPECT_FALSE(first.running);
    EXPECT_EQ(first.distM, 6000u);
    EXPECT_EQ(Record::page(r, 1, live).number, 2) << "the page after the laps kept is the live lap";
}

TEST_F(RaceRun, OutAndUnofficialLaps)
{
    start(60);
    runTo(kT0 + 3000, 2);
    race.close(CloseBy::Button);
    runTo(kT0 + 7200, 2);                // lap 2 not finished: OUT
    EXPECT_TRUE(race.clock().out());
    runTo(kT0 + 7200 + 3000, 2);         // lap 3, unofficial, finished
    race.close(CloseBy::Button);
    runTo(kT0 + 3 * 3600);

    const RaceRecord& r = race.record();
    ASSERT_EQ(r.lapCount, 3);
    EXPECT_EQ(r.laps[1].flags & LapRecord::kClosed, 0);
    EXPECT_NE(r.laps[1].flags & LapRecord::kOfficial, 0);
    EXPECT_EQ(r.laps[1].runSec, 3600u) << "a lap the bell caught ran the whole hour";
    EXPECT_EQ(r.laps[1].restSec, 0u);
    EXPECT_EQ(r.laps[2].flags & LapRecord::kOfficial, 0);
    EXPECT_NE(r.laps[2].flags & LapRecord::kClosed, 0);

    const Race::Summary s = race.summary();
    EXPECT_EQ(s.yards, 1);
    EXPECT_EQ(s.extra, 1);
    EXPECT_TRUE(s.out);
    EXPECT_EQ(s.avgSec, 3000u) << "only official laps in the average";
}

TEST_F(RaceRun, UndoPutsTheDistanceBackInTheLap)
{
    start(60);
    runTo(kT0 + 1000, 2);
    ASSERT_TRUE(race.close(CloseBy::Button));
    runTo(kT0 + 1005, 2);                // in REST: the lap stops at the finish
    EXPECT_EQ(race.lapDistM(), 2000u);
    ASSERT_TRUE(race.undo());            // it wasn't the finish: those metres count
    EXPECT_EQ(race.lapDistM(), 2010u);
    runTo(kT0 + 1100, 2);
    EXPECT_EQ(race.lapDistM(), 2200u);
}

TEST_F(RaceRun, FinishingAtDistance)
{
    start(60, 1000);
    // 1000 m in 100 s is faster than anyone runs: not before 125 s.
    runTo(kT0 + 100, 10);
    EXPECT_FALSE(race.autoClose());
    runTo(kT0 + 125, 10);
    EXPECT_TRUE(race.autoClose());
    EXPECT_EQ(race.clock().closedBy(), CloseBy::Distance);
    // The runner undoes it: no second finish at distance in this lap.
    ASSERT_TRUE(race.undo());
    runTo(kT0 + 200, 3);
    EXPECT_FALSE(race.autoClose());
    EXPECT_TRUE(race.close(CloseBy::Button));
    runTo(kT0 + 3600);
    EXPECT_EQ(race.record().laps[0].flags & LapRecord::kAuto, 0) << "finished by button in the end";
    // The next lap may finish at distance again.
    runTo(kT0 + 3600 + 400, 3);
    EXPECT_TRUE(race.autoClose());
    runTo(kT0 + 7200);
    EXPECT_NE(race.record().laps[1].flags & LapRecord::kAuto, 0);
}

TEST_F(RaceRun, EndingInARunAndInARest)
{
    start(60);
    runTo(kT0 + 3000, 2);
    race.close(CloseBy::Button);
    runTo(kT0 + 3600 + 1200, 2);
    race.finish();
    EXPECT_EQ(race.clock().phase(), Phase::Finished);
    const RaceRecord& r = race.record();
    ASSERT_EQ(r.lapCount, 2);
    EXPECT_EQ(r.laps[1].flags & LapRecord::kClosed, 0);
    EXPECT_EQ(r.laps[1].runSec, 1200u);
    const Race::Summary s = race.summary();
    EXPECT_EQ(s.yards, 1);
    EXPECT_FALSE(s.out) << "ending the race is not OUT";
    EXPECT_EQ(s.totalSec, 4800u);
    ASSERT_EQ(laps.ended.size(), 2u);
    EXPECT_EQ(laps.ended[1].endUtc, kT0 + 4800);
}

TEST_F(RaceRun, EndingInARest)
{
    start(60);
    runTo(kT0 + 3000, 2);
    race.close(CloseBy::Button);
    runTo(kT0 + 3300);
    race.finish();
    const RaceRecord& r = race.record();
    ASSERT_EQ(r.lapCount, 1);
    EXPECT_NE(r.laps[0].flags & LapRecord::kClosed, 0);
    EXPECT_EQ(r.laps[0].restSec, 300u);
    EXPECT_EQ(race.summary().yards, 1);
}

TEST_F(RaceRun, SomethingToSaveAfterEachChange)
{
    start(60);
    EXPECT_TRUE(race.dirty());
    race.clearDirty();
    runTo(kT0 + 100);
    EXPECT_FALSE(race.dirty()) << "a plain second is saved once a minute, not now";
    race.close(CloseBy::Button);
    EXPECT_TRUE(race.dirty());
    race.clearDirty();
    race.undo();
    EXPECT_TRUE(race.dirty());
    race.clearDirty();
    runTo(kT0 + 3600);
    EXPECT_TRUE(race.dirty()) << "a bell";
}

// -- The race state file ----------------------------------------------------------

TEST_F(RaceRun, SaveAndLoad)
{
    start(60);
    runTo(kT0 + 3000, 2, 150);
    race.close(CloseBy::Button);
    runTo(kT0 + 3600 + 600, 2);

    KernelFixture fx;
    RaceStore     store(fx.fileSystem, kPath);
    ASSERT_TRUE(store.save(race.record()));
    ASSERT_TRUE(store.load(gLoaded));
    EXPECT_EQ(gLoaded.lapCount, 1);
    EXPECT_EQ(gLoaded.laps[0].distM, 6000u);
    EXPECT_EQ(gLoaded.raceM, race.record().raceM);
    EXPECT_EQ(gLoaded.clock.startUtc, kT0);
    EXPECT_EQ(gLoaded.clock.lap, 2u);
    EXPECT_EQ(gLoaded.setup.yardMin, 60);
    EXPECT_FALSE(fx.fileSystem.exist("race.bin.tmp"));
    // The file holds only the laps kept, not all 300.
    EXPECT_LT(fx.fileSystem.readFile(kPath).size(), sizeof(RaceRecord) / 2);
}

TEST(RaceStore, NoFileOrADamagedOne)
{
    KernelFixture fx;
    RaceStore     store(fx.fileSystem, kPath);
    EXPECT_FALSE(store.load(gLoaded));

    fx.fileSystem.seedFile(kPath, "not a race");
    EXPECT_FALSE(store.load(gLoaded));
    EXPECT_FALSE(gLoaded.clock.active);
}

TEST(RaceStore, AFlippedByteIsCaught)
{
    RaceRecord& r = gRecord;
    RaceSession race(r);
    race.begin(kT0, setup(60), kT0, 1, 1);
    race.tick(kT0 + 100);

    KernelFixture fx;
    RaceStore     store(fx.fileSystem, kPath);
    ASSERT_TRUE(store.save(r));
    std::string bytes = fx.fileSystem.readFile(kPath);
    bytes[bytes.size() - 3] ^= 0x10;
    fx.fileSystem.seedFile(kPath, bytes);
    EXPECT_FALSE(store.load(gLoaded));
}

TEST(RaceStore, APowerCutDuringASaveKeepsTheLastGoodCopy)
{
    RaceRecord& r = gRecord;
    RaceSession race(r);
    race.begin(kT0, setup(60), kT0, 1, 1);
    race.tick(kT0 + 1000);
    race.close(CloseBy::Button);

    KernelFixture fx;
    RaceStore     store(fx.fileSystem, kPath);
    ASSERT_TRUE(store.save(r));
    const std::string good = fx.fileSystem.readFile(kPath);

    // The next save is cut off after its header (the failing write is the
    // first one to start past the limit).
    race.tick(kT0 + 3600);
    fx.fileSystem.failWritesAfterBytes = fx.fileSystem.bytesWritten + 10;
    EXPECT_FALSE(store.save(r));
    fx.fileSystem.failWritesAfterBytes = static_cast<size_t>(-1);
    EXPECT_EQ(fx.fileSystem.readFile(kPath), good);

    // Or the power goes with the new copy half written next to the old one.
    fx.fileSystem.seedFile("race.bin.tmp", good.substr(0, 30));
    ASSERT_TRUE(store.load(gLoaded));
    EXPECT_EQ(gLoaded.clock.lap, 1u);
    EXPECT_GE(gLoaded.clock.closedUtc, 0);

    // Or between removing the old copy and renaming the new one.
    std::string next;
    {
        KernelFixture fx2;
        RaceStore     s2(fx2.fileSystem, kPath);
        ASSERT_TRUE(s2.save(r));
        next = fx2.fileSystem.readFile(kPath);
    }
    KernelFixture fx3;
    fx3.fileSystem.seedFile("race.bin.tmp", next);
    RaceStore s3(fx3.fileSystem, kPath);
    ASSERT_TRUE(s3.load(gLoaded));
    EXPECT_EQ(gLoaded.clock.lap, 2u);
}

// -- The last race, for Home --------------------------------------------------------

TEST(LastRaceStore, SaveAndLoad)
{
    KernelFixture fx;
    LastRaceStore store(fx.fileSystem, "last.bin");
    Race::Summary s;
    EXPECT_FALSE(store.load(s)) << "no file yet";

    Race::Summary last;
    last.yards    = 37;
    last.extra    = 1;
    last.out      = true;
    last.totalM   = 248120;
    last.totalSec = 37 * 3600 + 1800;
    last.day      = 6;
    last.month    = 12;
    ASSERT_TRUE(store.save(last));
    ASSERT_TRUE(store.load(s));
    EXPECT_EQ(s.yards, 37);
    EXPECT_EQ(s.extra, 1);
    EXPECT_TRUE(s.out);
    EXPECT_EQ(s.totalM, 248120u);
    EXPECT_EQ(s.day, 6);
    EXPECT_EQ(s.month, 12);
}

TEST(LastRaceStore, ADamagedFileIsNotUsed)
{
    KernelFixture fx;
    LastRaceStore store(fx.fileSystem, "last.bin");
    Race::Summary last;
    last.yards = 12;
    ASSERT_TRUE(store.save(last));
    auto bytes = fx.fileSystem.readFile("last.bin");
    ASSERT_GT(bytes.size(), 20u);
    bytes[20] ^= 0x01;
    fx.fileSystem.seedFile("last.bin", bytes);
    Race::Summary s;
    EXPECT_FALSE(store.load(s));
    EXPECT_EQ(s.yards, 0) << "nothing half-read";
}

// -- Picking the race up again -----------------------------------------------------

/// Save @p r, then start again as the watch would: a fresh session from the file.
struct Restart : ::testing::Test {
    KernelFixture fx;
    RaceStore     store { fx.fileSystem, kPath };
};

TEST_F(Restart, MidLap)
{
    {
        RaceSession race(gRecord);
        race.begin(kT0, setup(60), kT0, 1, 1);
        race.tick(kT0);
        for (int64_t t = kT0 + 1; t <= kT0 + 1200; ++t) {
            race.tick(t);
            race.addDistance(2);
        }
        ASSERT_TRUE(store.save(gRecord));
    }
    // The app is stopped for 5 minutes, then opened again.
    ASSERT_TRUE(store.load(gLoaded));
    RaceSession again(gLoaded);
    ASSERT_TRUE(again.resume());
    const TickResult r = again.tick(kT0 + 1500);
    EXPECT_EQ(r.bells, 0u);
    EXPECT_EQ(again.clock().phase(), Phase::Run);
    EXPECT_EQ(again.clock().lap(), 1u);
    EXPECT_EQ(again.clock().runSec(), 1500u) << "the lap time comes from the start, not from the restart";
    EXPECT_EQ(again.lapDistM(), 2400u);
    // And the lap finishes as normal.
    EXPECT_TRUE(again.close(CloseBy::Button));
}

TEST_F(Restart, ABellWhileOffWithTheLapFinished)
{
    {
        RaceSession race(gRecord);
        race.begin(kT0, setup(60), kT0, 1, 1);
        race.tick(kT0 + 3000);
        ASSERT_TRUE(race.close(CloseBy::Button));
        ASSERT_TRUE(store.save(gRecord));
    }
    // Off from 50 min to 65 min: bell 1 rang meanwhile.
    ASSERT_TRUE(store.load(gLoaded));
    RaceSession again(gLoaded);
    Laps        laps;
    again.setSink(&laps);
    ASSERT_TRUE(again.resume());
    const TickResult r = again.tick(kT0 + 3900);
    EXPECT_EQ(r.bells, 1u);
    EXPECT_FALSE(r.out);
    EXPECT_FALSE(again.clock().out());
    EXPECT_EQ(again.clock().lap(), 2u);
    EXPECT_EQ(again.clock().phase(), Phase::Run);
    ASSERT_EQ(gLoaded.lapCount, 1);
    EXPECT_NE(gLoaded.laps[0].flags & LapRecord::kClosed, 0);
    EXPECT_EQ(again.summary().yards, 1);
    EXPECT_EQ(laps.ended.size(), 1u) << "the FIT file still gets the lap";
}

TEST_F(Restart, ABellWhileOffWithTheLapOpenIsOut)
{
    {
        RaceSession race(gRecord);
        race.begin(kT0, setup(60), kT0, 1, 1);
        race.tick(kT0 + 3000);
        ASSERT_TRUE(store.save(gRecord));
    }
    ASSERT_TRUE(store.load(gLoaded));
    RaceSession again(gLoaded);
    ASSERT_TRUE(again.resume());
    const TickResult r = again.tick(kT0 + 3900);
    EXPECT_TRUE(r.out);
    EXPECT_EQ(r.warning, Warning::None) << "no GO for a bell 5 minutes ago";
    EXPECT_TRUE(again.clock().out());
    EXPECT_EQ(again.clock().outLap(), 1u);
    EXPECT_EQ(again.summary().yards, 0);
    EXPECT_TRUE(again.summary().out);
}

TEST_F(Restart, AFinishedRaceIsNotResumedAsLive)
{
    {
        RaceSession race(gRecord);
        race.begin(kT0, setup(60), kT0, 1, 1);
        race.tick(kT0 + 1000);
        race.finish();
        race.clear();
        ASSERT_TRUE(store.save(gRecord));
    }
    ASSERT_TRUE(store.load(gLoaded));
    RaceSession again(gLoaded);
    EXPECT_FALSE(again.resume());
}

TEST_F(Restart, AnEndedRaceKeptForItsLapsIsNotResumed)
{
    {
        RaceSession race(gRecord);
        race.begin(kT0, setup(60), kT0, 1, 1);
        race.tick(kT0 + 1000);
        race.finish();
        ASSERT_TRUE(store.save(gRecord));   // kept, so its lap list can still be read
    }
    ASSERT_TRUE(store.load(gLoaded));
    EXPECT_EQ(gLoaded.lapCount, 1);
    RaceSession again(gLoaded);
    EXPECT_FALSE(again.resume());
}

TEST_F(Restart, ATimedStartStillWaiting)
{
    {
        RaceSession race(gRecord);
        race.begin(kT0 + 3600, setup(60), kT0, 1, 1);
        race.tick(kT0);
        ASSERT_TRUE(store.save(gRecord));
    }
    ASSERT_TRUE(store.load(gLoaded));
    RaceSession again(gLoaded);
    ASSERT_TRUE(again.resume());
    again.tick(kT0 + 600);
    EXPECT_EQ(again.clock().phase(), Phase::Waiting);
    EXPECT_EQ(again.clock().secLeft(), 3000u);
}

// -- Race length -------------------------------------------------------------------

Race::Setup lengthSetup(uint16_t yardMin, uint16_t raceMin, uint32_t loopM = 4000)
{
    Race::Setup s = setup(yardMin, loopM);
    s.raceMin     = raceMin;
    return s;
}

/// Run a session to the finish of lap @p last: each lap run at @p mps for
/// @p runSec, then the rest to its bell. The last lap is finished, not rested.
void runLaps(RaceSession& race, int64_t& now, uint32_t yardSec, uint32_t last, uint32_t runSec, uint32_t mps)
{
    for (uint32_t lap = 1; lap <= last; ++lap) {
        const int64_t bell0 = kT0 + static_cast<int64_t>(lap - 1) * yardSec;
        while (now < bell0 + runSec) {
            ++now;
            race.addDistance(mps);
            race.addHr(150);
            race.tick(now);
        }
        ASSERT_TRUE(race.close(CloseBy::Button)) << "lap " << lap;
        if (lap == last) {
            return;
        }
        while (now < bell0 + yardSec) {
            ++now;
            race.addHr(100);
            race.tick(now);
        }
    }
}

TEST_F(RaceRun, TwentyFourLapsFinishedEndByThemselves)
{
    race.begin(kT0, lengthSetup(60, 24 * 60), kT0, 5, 12);
    race.tick(kT0);
    now = kT0;
    runLaps(race, now, 3600, 24, 50 * 60, 2);   // 6000 m a lap
    const int64_t finish = now;
    EXPECT_EQ(finish, kT0 + 23 * 3600 + 50 * 60);
    race.clearDirty();
    runTo(finish + kUndoSec - 1);
    EXPECT_FALSE(race.clock().state().finished);

    ++now;
    const TickResult r = race.tick(now);
    EXPECT_TRUE(r.ended);
    EXPECT_TRUE(race.dirty()) << "saved straight away";
    EXPECT_EQ(race.clock().phase(), Phase::Finished);

    const RaceRecord& rec = race.record();
    EXPECT_EQ(rec.lapCount, 24);
    EXPECT_EQ(rec.yards, 24);
    EXPECT_EQ(rec.lapsEnded, 24);
    EXPECT_EQ(rec.laps[23].runSec, 50u * 60);
    EXPECT_EQ(rec.laps[23].restSec, 0u) << "no rest after the last lap";
    EXPECT_EQ(rec.laps[22].restSec, 10u * 60);
    EXPECT_EQ(rec.laps[23].distM, 6000u);

    ASSERT_EQ(laps.ended.size(), 24u);
    const LapEnd& last = laps.ended.back();
    EXPECT_EQ(last.lap, 24u);
    EXPECT_EQ(last.closedUtc, finish);
    EXPECT_EQ(last.endUtc, finish) << "FIT: no rest lap, the session ends at the finish";

    const Race::Summary s = race.summary();
    EXPECT_EQ(s.yards, 24);
    EXPECT_FALSE(s.out) << "the summary says FINISHED";
    EXPECT_EQ(s.totalSec, 23u * 3600 + 50 * 60);
    EXPECT_EQ(s.totalM, 24u * 6000);

    // End and save afterwards (the service calls it) changes nothing.
    race.finish();
    EXPECT_EQ(race.record().lapCount, 24);
    EXPECT_EQ(laps.ended.size(), 24u);
}

TEST_F(RaceRun, WhatIsRunDuringTheLastUndoDoesNotCount)
{
    // The race ends at the finish, though it is saved when the Undo is over:
    // the summary's and the FIT session's distance stop at the finish too.
    // (Found on the watch: 30 m walked in the Undo went into the session.)
    race.begin(kT0, lengthSetup(3, 9, 1000), kT0, 5, 12);
    race.tick(kT0);
    now = kT0;
    runLaps(race, now, 180, 3, 120, 8);   // 960 m a lap
    const uint32_t atFinish = race.record().raceM;
    EXPECT_EQ(atFinish, 3u * 960);
    runTo(now + kUndoSec, 3);             // walking on through the Undo
    ASSERT_TRUE(race.clock().state().finished);
    EXPECT_EQ(race.record().raceM, atFinish);
    EXPECT_EQ(race.summary().totalM, atFinish);
    ASSERT_EQ(laps.ended.size(), 3u);
    EXPECT_EQ(laps.ended.back().closeM, atFinish);
    EXPECT_EQ(laps.ended.back().endM, atFinish);
    runTo(now + 60, 3);
    EXPECT_EQ(race.record().raceM, atFinish) << "nothing counts after the end";
}

TEST_F(RaceRun, TheLastLapMissedIsOutAndTheRaceIsOver)
{
    race.begin(kT0, lengthSetup(60, 6 * 60), kT0, 5, 12);
    race.tick(kT0);
    now = kT0;
    runLaps(race, now, 3600, 5, 50 * 60, 2);
    runTo(kT0 + 5 * 3600, 0, 100);       // lap 6 starts
    runTo(kT0 + 6 * 3600 - 1, 1, 160);   // and is not finished
    ++now;
    race.addDistance(1);
    const TickResult r = race.tick(now);
    EXPECT_TRUE(r.out);
    EXPECT_TRUE(r.ended);
    const RaceRecord& rec = race.record();
    EXPECT_EQ(rec.lapCount, 6);
    EXPECT_EQ(rec.yards, 5);
    EXPECT_EQ(rec.laps[5].flags & LapRecord::kClosed, 0);
    const Race::Summary s = race.summary();
    EXPECT_TRUE(s.out);
    EXPECT_EQ(s.yards, 5);
    EXPECT_EQ(s.totalSec, 6u * 3600);
    EXPECT_EQ(laps.ended.back().endUtc, kT0 + 6 * 3600);
}

TEST_F(RaceRun, NoLimitIsUnchanged)
{
    start(60);
    EXPECT_EQ(race.clock().lastLap(), 0u);
    runLaps(race, now, 3600, 30, 50 * 60, 2);
    runTo(kT0 + 30 * 3600 + 5);
    EXPECT_EQ(race.clock().lap(), 31u);
    EXPECT_EQ(race.record().yards, 30);
    EXPECT_FALSE(race.clock().state().finished);
}

TEST_F(RaceRun, TheNineMinuteTestRace)
{
    race.begin(kT0, lengthSetup(3, 9, 1000), kT0, 5, 12);
    race.tick(kT0);
    now = kT0;
    EXPECT_EQ(race.clock().lastLap(), 3u);
    runLaps(race, now, 180, 3, 120, 8);   // 960 m in 2 minutes
    runTo(now + kUndoSec);
    EXPECT_TRUE(race.clock().state().finished);
    EXPECT_EQ(race.record().lapCount, 3);
    EXPECT_EQ(race.summary().yards, 3);
    EXPECT_EQ(race.summary().totalSec, 2u * 180 + 120);
    // FIT: 3 run laps, 2 rests, nothing after lap 3.
    ASSERT_EQ(laps.ended.size(), 3u);
    EXPECT_GT(laps.ended[0].endUtc, laps.ended[0].closedUtc);
    EXPECT_GT(laps.ended[1].endUtc, laps.ended[1].closedUtc);
    EXPECT_EQ(laps.ended[2].endUtc, laps.ended[2].closedUtc);
}

TEST_F(Restart, AfterTheEndTimeWithTheLastLapFinished)
{
    {
        RaceSession race(gRecord);
        race.begin(kT0, lengthSetup(60, 6 * 60), kT0, 1, 1);
        race.tick(kT0);
        int64_t now = kT0;
        runLaps(race, now, 3600, 6, 55 * 60, 2);
        // The watch goes off 3 s into lap 6's Undo.
        race.tick(now + 3);
        ASSERT_TRUE(store.save(gRecord));
    }
    // Opened again the next morning.
    ASSERT_TRUE(store.load(gLoaded));
    EXPECT_EQ(gLoaded.setup.raceMin, 6 * 60) << "the race length is in the race state";
    RaceSession again(gLoaded);
    Laps        laps;
    again.setSink(&laps);
    ASSERT_TRUE(again.resume());
    const TickResult r = again.tick(kT0 + 20 * 3600);
    EXPECT_TRUE(r.ended);
    EXPECT_FALSE(r.out);
    EXPECT_EQ(again.clock().phase(), Phase::Finished);
    EXPECT_EQ(again.clock().state().endUtc, kT0 + 5 * 3600 + 55 * 60) << "finished, at the finish";
    EXPECT_EQ(gLoaded.lapCount, 6);
    EXPECT_EQ(gLoaded.laps[5].restSec, 0u);
    EXPECT_FALSE(again.summary().out);
    EXPECT_EQ(again.summary().yards, 6);
    EXPECT_EQ(laps.ended.size(), 1u);
}

TEST_F(Restart, AfterTheEndTimeMidLapIsOut)
{
    {
        RaceSession race(gRecord);
        race.begin(kT0, lengthSetup(60, 6 * 60), kT0, 1, 1);
        race.tick(kT0);
        int64_t now = kT0;
        runLaps(race, now, 3600, 3, 50 * 60, 2);
        race.tick(kT0 + 3 * 3600 + 600);   // lap 4, 10 minutes in: the watch goes off
        ASSERT_TRUE(store.save(gRecord));
    }
    ASSERT_TRUE(store.load(gLoaded));
    RaceSession again(gLoaded);
    ASSERT_TRUE(again.resume());
    const TickResult r = again.tick(kT0 + 9 * 3600);
    EXPECT_TRUE(r.ended);
    EXPECT_TRUE(r.out);
    EXPECT_EQ(again.clock().outLap(), 4u) << "OUT where the bell caught it, as it would have been";
    EXPECT_EQ(again.clock().state().endUtc, kT0 + 6 * 3600) << "never a lap after the end";
    EXPECT_EQ(gLoaded.lapCount, 6);
    EXPECT_EQ(again.summary().yards, 3);
    EXPECT_TRUE(again.summary().out);
    EXPECT_EQ(again.summary().totalSec, 6u * 3600);
}

TEST_F(Restart, MidRaceWithARaceLength)
{
    {
        RaceSession race(gRecord);
        race.begin(kT0, lengthSetup(60, 6 * 60), kT0, 1, 1);
        race.tick(kT0);
        int64_t now = kT0;
        runLaps(race, now, 3600, 2, 50 * 60, 2);
        race.tick(kT0 + 2 * 3600 + 300);
        ASSERT_TRUE(store.save(gRecord));
    }
    ASSERT_TRUE(store.load(gLoaded));
    RaceSession again(gLoaded);
    ASSERT_TRUE(again.resume());
    EXPECT_EQ(again.clock().lastLap(), 6u);
    TickResult r = again.tick(kT0 + 2 * 3600 + 400);
    EXPECT_FALSE(r.ended);
    EXPECT_EQ(again.clock().lap(), 3u);
    // On to the end, finishing every lap.
    int64_t now = again.clock().now();
    for (uint32_t lap = 3; lap <= 6; ++lap) {
        const int64_t bell0 = kT0 + static_cast<int64_t>(lap - 1) * 3600;
        while (now < bell0 + 50 * 60) {
            again.tick(++now);
        }
        ASSERT_TRUE(again.close(CloseBy::Button));
        while (now < bell0 + 50 * 60 + static_cast<int64_t>(kUndoSec)) {
            r = again.tick(++now);
        }
        if (lap < 6) {
            EXPECT_FALSE(r.ended);
            while (now < bell0 + 3600) {
                again.tick(++now);
            }
        }
    }
    EXPECT_TRUE(r.ended);
    EXPECT_EQ(again.summary().yards, 6);
    EXPECT_FALSE(again.summary().out);
}

TEST_F(Restart, AnRc1RaceFileIsReadAsNoLimit)
{
    // A race saved by 1.0.0-rc1: version 1, where the race length's two
    // bytes were padding and could hold anything.
    {
        RaceSession race(gRecord);
        race.begin(kT0, setup(60), kT0, 1, 1);
        race.tick(kT0 + 1200);
        gRecord.setup.raceMin = 0xBEEF;
        ASSERT_TRUE(store.save(gRecord));
    }
    std::string bytes = fx.fileSystem.readFile(kPath);
    ASSERT_GE(bytes.size(), 16u);
    bytes[4] = 1;   // the header's version, little-endian
    bytes[5] = 0;
    fx.fileSystem.seedFile(kPath, bytes);

    ASSERT_TRUE(store.load(gLoaded));
    EXPECT_EQ(gLoaded.setup.raceMin, 0) << "No limit";
    RaceSession again(gLoaded);
    ASSERT_TRUE(again.resume());
    EXPECT_EQ(again.clock().lastLap(), 0u);
    EXPECT_EQ(again.clock().lap(), 1u);
}

TEST_F(Restart, AnRc2RaceFileIsReadWithGpsInRestsOff)
{
    // Version 2 (rc2): Setup's last byte and the record's last two spare
    // bytes were padding.
    {
        RaceSession race(gRecord);
        race.begin(kT0, setup(60), kT0, 1, 1);
        race.tick(kT0 + 1200);
        gRecord.setup.gpsInRests = true;
        gRecord.untimed          = 7;
        ASSERT_TRUE(store.save(gRecord));
    }
    ASSERT_TRUE(store.load(gLoaded));
    EXPECT_TRUE(gLoaded.setup.gpsInRests) << "version 3 keeps them";
    EXPECT_EQ(gLoaded.untimed, 7);

    std::string bytes = fx.fileSystem.readFile(kPath);
    ASSERT_GE(bytes.size(), 16u);
    EXPECT_EQ(bytes[4], 3) << "rc3 writes version 3";
    bytes[4] = 2;
    bytes[5] = 0;
    fx.fileSystem.seedFile(kPath, bytes);
    ASSERT_TRUE(store.load(gLoaded));
    EXPECT_FALSE(gLoaded.setup.gpsInRests);
    EXPECT_EQ(gLoaded.untimed, 0);
    RaceSession again(gLoaded);
    EXPECT_TRUE(again.resume());
}

// -- "I'm still in" ----------------------------------------------------------------

TEST_F(RaceRun, StillInCountsTheLapsSinceOut)
{
    start(60);
    runTo(kT0 + 3000, 2);
    ASSERT_TRUE(race.close(CloseBy::Button));   // lap 1: 50:00
    runTo(kT0 + 2 * 3600, 2);                   // lap 2 not finished: OUT
    ASSERT_TRUE(race.clock().out());
    runTo(kT0 + 2 * 3600 + 2400, 2);
    ASSERT_TRUE(race.close(CloseBy::Button));   // lap 3, unofficial: 40:00
    runTo(kT0 + 4 * 3600, 2);                   // lap 4 not finished, unofficial
    runTo(kT0 + 4 * 3600 + 600, 2);             // lap 5 in progress
    EXPECT_FALSE(race.liveLap().official);
    ASSERT_EQ(race.summary().yards, 1);
    ASSERT_EQ(race.summary().extra, 1);
    race.clearDirty();

    ASSERT_TRUE(race.stillIn());
    EXPECT_TRUE(race.dirty());
    EXPECT_FALSE(race.clock().out());
    EXPECT_TRUE(race.liveLap().official) << "the lap in progress is official again";

    const RaceRecord& r = race.record();
    ASSERT_EQ(r.lapCount, 4);
    for (int i = 0; i < 4; ++i) {
        EXPECT_NE(r.laps[i].flags & LapRecord::kOfficial, 0) << "lap " << i + 1;
        EXPECT_NE(r.laps[i].flags & LapRecord::kClosed, 0) << "lap " << i + 1;
    }
    EXPECT_NE(r.laps[1].flags & LapRecord::kNotTimed, 0) << "lap 2: no finish press";
    EXPECT_EQ(r.laps[2].flags & LapRecord::kNotTimed, 0) << "lap 3 was finished: its time is real";
    EXPECT_NE(r.laps[3].flags & LapRecord::kNotTimed, 0);
    EXPECT_FALSE(Record::page(r, 1, race.liveLap()).timed);
    EXPECT_TRUE(Record::page(r, 2, race.liveLap()).timed);
    EXPECT_EQ(r.untimed, 2);

    const Race::Summary s = race.summary();
    EXPECT_EQ(s.yards, 4);
    EXPECT_EQ(s.extra, 0);
    EXPECT_FALSE(s.out);
    EXPECT_EQ(s.bestSec, 2400u);
    EXPECT_EQ(s.avgSec, 2700u) << "laps 1 and 3 only: NOT TIMED laps are left out";

    // Lap 5 finished counts as official, and a later OUT works as before.
    runTo(kT0 + 4 * 3600 + 3000, 2);
    ASSERT_TRUE(race.close(CloseBy::Button));
    runTo(kT0 + 6 * 3600, 2);   // lap 6 not finished
    EXPECT_TRUE(race.clock().out());
    EXPECT_EQ(race.clock().outLap(), 6u);
    EXPECT_EQ(race.summary().yards, 5);
}

TEST_F(RaceRun, StillInDuringARestAfterAnUnofficialLap)
{
    start(60);
    runTo(kT0 + 3600, 2);                       // lap 1 not finished: OUT
    runTo(kT0 + 3600 + 1800, 2);
    ASSERT_TRUE(race.close(CloseBy::Button));   // lap 2, unofficial
    runTo(kT0 + 3600 + 2000);
    ASSERT_TRUE(race.stillIn());
    runTo(kT0 + 7200);                          // lap 2's bell: it counts
    const Race::Summary s = race.summary();
    EXPECT_EQ(s.yards, 2);
    EXPECT_EQ(s.extra, 0);
    EXPECT_EQ(s.avgSec, 1800u);
    EXPECT_FALSE(s.out);
}

TEST_F(RaceRun, StillInOnlyWhenOut)
{
    start(60);
    runTo(kT0 + 600, 2);
    EXPECT_FALSE(race.stillIn());
    runTo(kT0 + 3600 + 600, 2);   // OUT at lap 1
    race.finish();
    EXPECT_FALSE(race.stillIn()) << "not once the race is over";
    EXPECT_TRUE(race.summary().out);
}

TEST_F(Restart, NotTimedLapsAreKept)
{
    {
        RaceSession race(gRecord);
        race.begin(kT0, setup(60), kT0, 1, 1);
        race.tick(kT0 + 3600 + 60);   // lap 1 open at its bell: OUT
        ASSERT_TRUE(race.stillIn());
        ASSERT_TRUE(store.save(gRecord));
    }
    ASSERT_TRUE(store.load(gLoaded));
    EXPECT_EQ(gLoaded.untimed, 1);
    EXPECT_NE(gLoaded.laps[0].flags & LapRecord::kNotTimed, 0);
    RaceSession again(gLoaded);
    ASSERT_TRUE(again.resume());
    EXPECT_FALSE(again.clock().out());
    EXPECT_EQ(again.summary().yards, 1);
    EXPECT_EQ(again.summary().avgSec, 0u) << "no lap with a time yet";
    EXPECT_EQ(again.summary().bestSec, 0u);
}

// -- A race left off for 12 hours ----------------------------------------------------

TEST_F(Restart, ARaceLeftOffForTwelveHoursEndsWhenTheWatchWentOff)
{
    {
        RaceSession race(gRecord);
        race.begin(kT0, setup(60), kT0, 1, 1);
        race.tick(kT0);
        for (int64_t t = kT0 + 1; t <= kT0 + 3000; ++t) {
            race.addDistance(2);
            race.tick(t);
        }
        ASSERT_TRUE(race.close(CloseBy::Button));
        for (int64_t t = kT0 + 3001; t <= kT0 + 3600 + 1200; ++t) {
            race.addDistance(2);
            race.tick(t);
        }
        ASSERT_TRUE(store.save(gRecord));   // lap 2, 20 minutes in: the watch goes flat
    }
    ASSERT_TRUE(store.load(gLoaded));
    RaceSession again(gLoaded);
    Laps        laps;
    again.setSink(&laps);
    ASSERT_TRUE(again.resume());
    const int64_t off = kT0 + 4800;
    EXPECT_FALSE(again.endIfLeftOff(off + kLeftOffSec - 1)) << "under 12 hours: the race carries on";
    ASSERT_TRUE(again.endIfLeftOff(off + kLeftOffSec));
    EXPECT_EQ(again.clock().phase(), Phase::Finished);
    EXPECT_TRUE(again.dirty());
    const Race::Summary s = again.summary();
    EXPECT_EQ(s.yards, 1);
    EXPECT_EQ(s.extra, 0);
    EXPECT_TRUE(s.out) << "lap 2 was open: its bell would have made it OUT";
    EXPECT_EQ(s.totalSec, 4800u) << "the race time stops when the watch went off";
    EXPECT_EQ(s.totalM, 8400u);
    ASSERT_EQ(laps.ended.size(), 1u);
    EXPECT_EQ(laps.ended[0].endUtc, off);
    ASSERT_EQ(gLoaded.lapCount, 2);
    EXPECT_EQ(gLoaded.laps[1].runSec, 1200u);
    EXPECT_EQ(gLoaded.laps[1].distM, 2400u);
}

TEST_F(Restart, ARaceLeftOffInARestEndsWithTheLapFinished)
{
    {
        RaceSession race(gRecord);
        race.begin(kT0, setup(60), kT0, 1, 1);
        race.tick(kT0 + 3000);
        ASSERT_TRUE(race.close(CloseBy::Button));
        race.tick(kT0 + 3100);
        ASSERT_TRUE(store.save(gRecord));
    }
    ASSERT_TRUE(store.load(gLoaded));
    RaceSession again(gLoaded);
    ASSERT_TRUE(again.resume());
    ASSERT_TRUE(again.endIfLeftOff(kT0 + 3100 + 2 * kLeftOffSec));
    const Race::Summary s = again.summary();
    EXPECT_EQ(s.yards, 1);
    EXPECT_FALSE(s.out);
    EXPECT_EQ(s.totalSec, 3100u);
}

TEST_F(Restart, ATimedStartIsNotEndedByTheTwelveHourRule)
{
    {
        RaceSession race(gRecord);
        race.begin(kT0 + 20 * 3600, setup(60), kT0, 1, 1);
        race.tick(kT0);
        ASSERT_TRUE(store.save(gRecord));
    }
    ASSERT_TRUE(store.load(gLoaded));
    RaceSession again(gLoaded);
    ASSERT_TRUE(again.resume());
    EXPECT_FALSE(again.endIfLeftOff(kT0 + 19 * 3600)) << "off overnight, back before the start";
    again.tick(kT0 + 19 * 3600);
    EXPECT_EQ(again.clock().phase(), Phase::Waiting);
}

// -- GPS in rests ------------------------------------------------------------------

TEST_F(RaceRun, GpsInRestsOffSwitchesTheReceiverOffInTheRest)
{
    start(60);
    runTo(kT0 + 1800, 2);
    EXPECT_TRUE(race.wantsGps()) << "always on in RUN";
    ASSERT_TRUE(race.close(CloseBy::Button));
    EXPECT_TRUE(race.wantsGps()) << "on while the finish can be undone";
    runTo(kT0 + 1800 + kUndoSec);
    EXPECT_FALSE(race.wantsGps()) << "off once the Undo is over";
    runTo(kT0 + 3600 - kGpsWakeSec - 1);
    EXPECT_FALSE(race.wantsGps());
    runTo(kT0 + 3600 - kGpsWakeSec);
    EXPECT_TRUE(race.wantsGps()) << "back on 2 minutes before the bell";
    runTo(kT0 + 3600);
    EXPECT_TRUE(race.wantsGps());
}

TEST_F(RaceRun, GpsInRestsOnKeepsItOn)
{
    Race::Setup s = setup(60);
    s.gpsInRests  = true;
    race.begin(kT0, s, kT0, 5, 12);
    race.tick(kT0);
    now = kT0;
    runTo(kT0 + 1800, 2);
    ASSERT_TRUE(race.close(CloseBy::Button));
    runTo(kT0 + 2400);
    EXPECT_TRUE(race.wantsGps());
}

TEST_F(RaceRun, GpsOffIsOffThroughout)
{
    Race::Setup s = setup(60);
    s.gps         = false;
    race.begin(kT0 + 600, s, kT0, 5, 12);
    race.tick(kT0);
    now = kT0;
    EXPECT_FALSE(race.wantsGps());
    runTo(kT0 + 1200);
    EXPECT_FALSE(race.wantsGps());
}

TEST_F(RaceRun, GpsOnBeforeATimedStart)
{
    race.begin(kT0 + 600, setup(60), kT0, 5, 12);
    race.tick(kT0);
    EXPECT_TRUE(race.wantsGps()) << "a fix before the start, so lap 1 is measured from GO";
}

// -- Charge in this rest -----------------------------------------------------------

TEST_F(RaceRun, ChargeInThisRestOncePerRest)
{
    start(60);
    runTo(kT0 + 1800, 2);
    EXPECT_EQ(race.chargePrompt(35, false), ChargePrompt::None) << "not in RUN";
    ASSERT_TRUE(race.close(CloseBy::Button));
    EXPECT_EQ(race.chargePrompt(35, false), ChargePrompt::None) << "not while the finish can be undone";
    runTo(kT0 + 1800 + kUndoSec);
    EXPECT_EQ(race.chargePrompt(35, false), ChargePrompt::Low);
    EXPECT_EQ(race.chargePrompt(35, false), ChargePrompt::None) << "once a rest";
    EXPECT_EQ(race.chargePrompt(15, false), ChargePrompt::None);

    // The next rest, lower.
    runTo(kT0 + 3600 + 1800, 2);
    ASSERT_TRUE(race.close(CloseBy::Button));
    runTo(kT0 + 3600 + 1800 + kUndoSec);
    EXPECT_EQ(race.chargePrompt(15, false), ChargePrompt::VeryLow);
}

TEST_F(RaceRun, ChargeInThisRestLevels)
{
    start(60);
    runTo(kT0 + 1800, 2);
    ASSERT_TRUE(race.close(CloseBy::Button));
    runTo(kT0 + 1800 + kUndoSec);
    EXPECT_EQ(race.chargePrompt(-1, false), ChargePrompt::None) << "battery not known yet";
    EXPECT_EQ(race.chargePrompt(40, false), ChargePrompt::None) << "40% is enough";
    for (int lap = 2; lap <= 5; ++lap) {
        const int64_t bell = kT0 + static_cast<int64_t>(lap - 1) * 3600;
        runTo(bell + 1800, 2);
        ASSERT_TRUE(race.close(CloseBy::Button));
        runTo(bell + 1800 + kUndoSec);
        switch (lap) {
        case 2: EXPECT_EQ(race.chargePrompt(39, false), ChargePrompt::Low); break;
        case 3: EXPECT_EQ(race.chargePrompt(20, false), ChargePrompt::Low); break;
        case 4: EXPECT_EQ(race.chargePrompt(19, false), ChargePrompt::VeryLow); break;
        case 5: EXPECT_EQ(race.chargePrompt(5, true), ChargePrompt::None) << "charging"; break;
        }
    }
}

TEST_F(RaceRun, NoChargePromptAfterTheLastLap)
{
    race.begin(kT0, lengthSetup(60, 2 * 60), kT0, 5, 12);
    race.tick(kT0);
    now = kT0;
    runTo(kT0 + 1800, 2);
    ASSERT_TRUE(race.close(CloseBy::Button));
    runTo(kT0 + 1800 + kUndoSec);
    EXPECT_EQ(race.chargePrompt(10, false), ChargePrompt::VeryLow) << "lap 1 of 2";
    runTo(kT0 + 3600 + 1800, 2);
    ASSERT_TRUE(race.close(CloseBy::Button));
    runTo(kT0 + 3600 + 1800 + kUndoSec);
    EXPECT_EQ(race.clock().phase(), Phase::Finished);
    EXPECT_EQ(race.chargePrompt(10, false), ChargePrompt::None) << "the race is over";
}

} // namespace
