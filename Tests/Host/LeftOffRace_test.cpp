/**
 * @file    LeftOffRace_test.cpp
 * @brief   A race file as BCKYRD 1.0.0-rc1 left it after the watch went flat
 *          twice (fixtures/left-off-race.bin): read by today's code, and what
 *          today's code makes of it.
 *
 * The file is made up (fixtures/make_left_off_race.py writes it; every number
 * is invented), but the story happened in a real race: the watch went flat
 * 40 minutes into lap 13 (OUT at its bell, laps 14 to 23 unofficial), and
 * again 23:35 into lap 24. The race was never ended, so it is still open in
 * the file.
 */

#include <gtest/gtest.h>

#include <fstream>
#include <iterator>
#include <string>

#include "KernelTestDoubles.hpp"
#include "RaceRecord.hpp"
#include "RaceSession.hpp"

namespace {

using namespace Backyard;
using SDK::TestSupport::KernelFixture;

constexpr char    kPath[]   = "race.bin";
constexpr int64_t kStart    = 1798880400;   // Saturday 2 January 2027, 09:00:00 UTC
constexpr int64_t kLastSave = 1798964615;   // Sunday 3 January, 08:23:35: the watch went flat

/// The record is about 5 KB: static, as in the service.
RaceRecord gRace;

std::string fixture(const char* name)
{
    std::ifstream f(std::string(BCKYRD_FIXTURE_DIR) + "/" + name, std::ios::binary);
    return std::string(std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>());
}

struct LeftOffRace : ::testing::Test {
    KernelFixture fx;
    RaceStore     store { fx.fileSystem, kPath };

    void SetUp() override
    {
        const std::string bytes = fixture("left-off-race.bin");
        ASSERT_EQ(bytes.size(), 508u) << "the header, the record and 23 laps";
        fx.fileSystem.seedFile(kPath, bytes);
        ASSERT_TRUE(store.load(gRace));
    }
};

TEST_F(LeftOffRace, ReadsAsRc1LeftIt)
{
    const RaceRecord& r = gRace;
    EXPECT_EQ(r.clock.startUtc, kStart);
    EXPECT_EQ(r.clock.lastUtc, kLastSave);
    EXPECT_EQ(r.clock.yardSec, 3600u);
    EXPECT_EQ(r.clock.lap, 24u);
    EXPECT_EQ(r.clock.outLap, 13u);
    EXPECT_TRUE(r.clock.active);
    EXPECT_FALSE(r.clock.finished);
    EXPECT_EQ(r.setup.yardMin, 60);
    EXPECT_EQ(r.setup.raceMin, 0) << "rc1: No limit";
    EXPECT_EQ(r.setup.loopM, 6706u);
    EXPECT_TRUE(r.setup.gps);
    EXPECT_FALSE(r.setup.gpsInRests);
    EXPECT_EQ(r.raceM, 163559u) << "rc1 counted the rests too";
    EXPECT_EQ(r.cur.startM, 161871u);
    EXPECT_EQ(r.yards, 12);
    EXPECT_EQ(r.extra, 10);
    EXPECT_EQ(r.lapsEnded, 23);
    EXPECT_EQ(r.lapCount, 23);
    EXPECT_EQ(r.fitParts, 2);
    EXPECT_EQ(r.bestSec, 3010u);
    EXPECT_EQ(r.runSumSec, 38447u);
    EXPECT_EQ(r.untimed, 0);

    uint32_t lapsM = 0;
    for (uint16_t i = 0; i < r.lapCount; ++i) {
        lapsM += r.laps[i].distM;
    }
    EXPECT_EQ(lapsM, 147051u) << "the laps themselves: the rests' 14.8 km and lap 24 so far are not in them";

    // Lap 13: open when its bell rang, so OUT.
    EXPECT_EQ(r.laps[12].flags, LapRecord::kOfficial);
    EXPECT_EQ(r.laps[12].runSec, 3600u);
    EXPECT_EQ(r.laps[12].distM, 5512u);
    // Lap 14: finished 8:12 in, with no distance.
    EXPECT_EQ(r.laps[13].flags, LapRecord::kClosed);
    EXPECT_EQ(r.laps[13].runSec, 492u);
    EXPECT_EQ(r.laps[13].distM, 0u);
}

TEST_F(LeftOffRace, OpenedDaysLaterItEndsWhenTheWatchWentFlat)
{
    // rc1 or rc2 would count every bell since as an unofficial lap, and the
    // race time to today. Today's code ends it at the last time saved.
    RaceSession race(gRace);
    ASSERT_TRUE(race.resume());
    const int64_t later = kLastSave + 3 * 24 * 3600;
    ASSERT_TRUE(race.endIfLeftOff(later));
    EXPECT_EQ(race.clock().phase(), Phase::Finished);

    const Race::Summary s = race.summary();
    EXPECT_EQ(s.yards, 12);
    EXPECT_EQ(s.extra, 10);
    EXPECT_TRUE(s.out) << "12 laps, OUT AT LAP 13";
    EXPECT_EQ(race.clock().outLap(), 13u);
    EXPECT_EQ(s.totalSec, 23u * 3600 + 23 * 60 + 35) << "23:23:35, from the start to the last save";
    ASSERT_EQ(gRace.lapCount, 24);
    EXPECT_EQ(gRace.laps[23].runSec, 1415u);
    EXPECT_EQ(gRace.laps[23].distM, 1688u);
    EXPECT_EQ(gRace.laps[23].flags, 0) << "lap 24: unofficial, not finished";
}

TEST_F(LeftOffRace, StillInTwentyFiveMinutesLater)
{
    // Reopened 25 minutes after the watch went flat again, before lap 25's
    // bell, and "I'm still in" from the race menu.
    RaceSession race(gRace);
    ASSERT_TRUE(race.resume());
    const int64_t t = kLastSave + 25 * 60;
    EXPECT_FALSE(race.endIfLeftOff(t)) << "off 25 minutes, not 12 hours";
    const TickResult r = race.tick(t);
    EXPECT_EQ(r.bells, 0u);
    ASSERT_TRUE(race.clock().out());
    ASSERT_TRUE(race.stillIn());

    const Race::Summary s = race.summary();
    EXPECT_EQ(s.yards, 23);
    EXPECT_EQ(s.extra, 0);
    EXPECT_FALSE(s.out);
    EXPECT_EQ(gRace.untimed, 1);
    EXPECT_NE(gRace.laps[12].flags & LapRecord::kNotTimed, 0) << "lap 13: NOT TIMED";
    for (int i = 13; i < 23; ++i) {
        EXPECT_EQ(gRace.laps[i].flags & LapRecord::kNotTimed, 0) << "lap " << i + 1 << " keeps its time";
        EXPECT_NE(gRace.laps[i].flags & LapRecord::kOfficial, 0) << "lap " << i + 1;
    }
    EXPECT_EQ(s.bestSec, 492u) << "lap 14's 8:12, as the watch recorded it";
    EXPECT_EQ(s.avgSec, 3177u) << "52:57, over the 22 laps with a time";
    EXPECT_TRUE(race.liveLap().official) << "lap 24 is official";

    // Saved by today's code and read back: the same.
    ASSERT_TRUE(store.save(gRace));
    static RaceRecord again;
    ASSERT_TRUE(store.load(again));
    EXPECT_EQ(again.untimed, 1);
    EXPECT_EQ(again.yards, 23);
    EXPECT_EQ(again.clock.outLap, 0u);
}

} // namespace
