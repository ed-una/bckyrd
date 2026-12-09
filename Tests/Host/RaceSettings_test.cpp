/**
 * @file    RaceSettings_test.cpp
 * @brief   The race settings: R1 cycles each list, a damaged settings file is
 *          put right, and the units start from the watch's own setting.
 */

#include <gtest/gtest.h>

#include "RaceSettings.hpp"

namespace {

using namespace RaceSettings;

TEST(RaceSettings, Defaults)
{
    const Race::Setup s;
    EXPECT_EQ(s.yardMin, 60);
    EXPECT_EQ(s.loopM, 6706u);
    EXPECT_EQ(s.lapClose, Race::LapClose::Button) << "Lap close: Button only, Edward's choice";
}

TEST(RaceSettings, StartEveryCyclesAndWrapsAround)
{
    uint16_t v = 60;
    for (size_t i = 0; i < sizeof(kYardMins) / sizeof(kYardMins[0]); ++i) {
        v = nextYardMin(v);
    }
    EXPECT_EQ(v, 60) << "all the way round";
    EXPECT_EQ(nextYardMin(60), 45);
    EXPECT_EQ(nextYardMin(7), kYardMins[0]) << "a value not in the list starts again";
}

TEST(RaceSettings, RaceLengthCyclesAfterNoLimit)
{
    EXPECT_EQ(Race::Setup{}.raceMin, 0) << "No limit by default";
    EXPECT_EQ(nextRaceMin(0), 6 * 60);
    EXPECT_EQ(nextRaceMin(6 * 60), 12 * 60);
    EXPECT_EQ(nextRaceMin(12 * 60), 24 * 60);
    EXPECT_EQ(nextRaceMin(24 * 60), 36 * 60);
    EXPECT_EQ(nextRaceMin(36 * 60), 48 * 60);
#ifdef BCKYRD_TEST_YARDS
    EXPECT_EQ(nextRaceMin(48 * 60), 9);
    EXPECT_EQ(nextRaceMin(9), 0);
#else
    EXPECT_EQ(nextRaceMin(48 * 60), 0) << "back to No limit";
    EXPECT_FALSE(validRaceMin(9)) << "9 minutes is the test build's only";
#endif
    EXPECT_EQ(nextRaceMin(100), 0) << "a value not in the list starts again";
}

TEST(RaceSettings, LapsInTheRace)
{
    EXPECT_EQ(lastLap(0, 60), 0u) << "No limit";
    EXPECT_EQ(lastLap(24 * 60, 60), 24u);
    EXPECT_EQ(lastLap(48 * 60, 15), 192u) << "the most laps on offer";
    EXPECT_EQ(lastLap(6 * 60, 45), 8u);
    EXPECT_EQ(lastLap(9, 3), 3u) << "the test race";
    // A length that doesn't divide: the whole laps that fit, at least one.
    EXPECT_EQ(lastLap(100, 60), 1u);
    EXPECT_EQ(lastLap(9, 60), 1u);
    EXPECT_EQ(lastLap(130, 60), 2u);
}

TEST(RaceSettings, EveryRaceLengthOnOfferDividesByEveryStartEvery)
{
    // The release's lists, whatever this build has.
    for (int race : { 6 * 60, 12 * 60, 24 * 60, 36 * 60, 48 * 60 }) {
        for (uint16_t yard : kYardMins) {
            EXPECT_EQ(race % yard, 0) << race << " min by " << yard << " min";
        }
    }
    EXPECT_EQ(9 % 3, 0) << "the test race by the test lap";
}

TEST(RaceSettings, LapDistanceCyclesAndWrapsAround)
{
    EXPECT_EQ(nextLoopM(6706), 4000u);
    EXPECT_EQ(nextLoopM(3219), 6706u);
    EXPECT_EQ(nextLoopM(1234), 6706u);
}

TEST(RaceSettings, ADamagedFileIsPutRight)
{
    Race::Setup s;
    s.yardMin  = 7;
    s.loopM    = 123;
    s.lapClose = static_cast<Race::LapClose>(9);
    s.raceMin  = 0xFFFF;
    sanitize(s);
    EXPECT_EQ(s.raceMin, 0) << "a race length not on offer: No limit";
    EXPECT_EQ(s.yardMin, 60);
    EXPECT_EQ(s.loopM, 6706u);
    EXPECT_EQ(s.lapClose, Race::LapClose::Button);

    Race::Setup good;
    good.yardMin  = 20;
    good.loopM    = 5000;
    good.lapClose = Race::LapClose::AtDistance;
    good.raceMin  = 24 * 60;
    sanitize(good);
    EXPECT_EQ(good.raceMin, 24 * 60);
    EXPECT_EQ(good.yardMin, 20);
    EXPECT_EQ(good.loopM, 5000u);
    EXPECT_EQ(good.lapClose, Race::LapClose::AtDistance);
}

TEST(RaceSettings, UnitsFollowTheWatchUntilChosen)
{
    Race::Setup s;
    applyWatchUnits(s, true);
    EXPECT_TRUE(s.imperial);
    applyWatchUnits(s, false);
    EXPECT_FALSE(s.imperial);

    s.imperial = true;
    s.unitsSet = true;   // the runner chose miles
    applyWatchUnits(s, false);
    EXPECT_TRUE(s.imperial);
}

#ifdef BCKYRD_TEST_YARDS
TEST(RaceSettings, TheTestBuildHasThreeMinuteLaps)
{
    EXPECT_TRUE(validYardMin(3));
}
#else
TEST(RaceSettings, TheRaceBuildHasNoThreeMinuteLaps)
{
    EXPECT_FALSE(validYardMin(3));
}
#endif

} // namespace
