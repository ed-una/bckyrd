/**
 * @file    DistanceFilter_test.cpp
 * @brief   GPS distance with the jumps taken out: a clean track, a stray
 *          position, a jump of 65 km, a runner standing still, a race past
 *          65.5 km, and a whole lap of a made-up 4 km loop.
 */

#include <gtest/gtest.h>

#include <cmath>
#include <cstdio>
#include <random>
#include <string>
#include <vector>

#include "DistanceFilter.hpp"

namespace {

using Backyard::DistanceFilter;

constexpr double kLat0 = 51.5000;
constexpr double kLon0 = -0.1200;
/// Metres per degree of latitude on the filter's earth.
const double kMPerDeg = 2.0 * 3.14159265358979323846 * 6371008.8 / 360.0;

double northOf(double metres)
{
    return kLat0 + metres / kMPerDeg;
}

TEST(DistanceFilter, TheEarliestALapCouldBeRun)
{
    EXPECT_EQ(DistanceFilter::earliestSec(8000), 1000u);
    EXPECT_EQ(DistanceFilter::earliestSec(6706), 839u) << "838.25 s, rounded up";
    EXPECT_EQ(DistanceFilter::earliestSec(1000), 125u);
    EXPECT_EQ(DistanceFilter::earliestSec(0), 0u);
}

TEST(DistanceFilter, MetresBetweenTwoPositions)
{
    EXPECT_NEAR(DistanceFilter::metresBetween(kLat0, kLon0, northOf(1000), kLon0), 1000.0, 0.01);
    EXPECT_NEAR(DistanceFilter::metresBetween(kLat0, kLon0, kLat0, kLon0), 0.0, 1e-9);
}

TEST(DistanceFilter, ACleanTrackAddsUp)
{
    // 6706 m at 3 m/s, a position each second.
    DistanceFilter f;
    uint32_t ms = 0;
    for (int s = 0; s <= 6706 / 3 + 1; ++s, ms += 1000) {
        f.add(northOf(std::fmin(3.0 * s, 6706.0)), kLon0, ms);
    }
    EXPECT_NEAR(f.total(), 6706.0, 6.0);
    EXPECT_EQ(f.rejected(), 0u);
}

TEST(DistanceFilter, AStrayPositionIsIgnored)
{
    DistanceFilter f;
    uint32_t ms = 0;
    double   m  = 0.0;
    for (int s = 0; s < 100; ++s, ms += 1000, m += 3.0) {
        // One position 2 km off, in the middle.
        const double at = (s == 50) ? m + 2000.0 : m;
        f.add(northOf(at), kLon0, ms);
    }
    EXPECT_NEAR(f.total(), 297.0, 6.0);
    EXPECT_EQ(f.rejected(), 1u);
}

TEST(DistanceFilter, AJumpToANewFixCountsNothing)
{
    // Without a filter: a lap "at distance" after 30 s with 65 km on it. Here the
    // GPS lands 65 km away and stays there: the jump adds nothing.
    DistanceFilter f;
    uint32_t ms = 0;
    for (int s = 0; s < 30; ++s, ms += 1000) {
        f.add(northOf(3.0 * s), kLon0, ms);
    }
    const double before = f.total();
    for (int s = 0; s < 30; ++s, ms += 1000) {
        f.add(northOf(65000.0 + 3.0 * s), kLon0, ms);
    }
    EXPECT_LT(f.total(), before + 90.0) << "only the running after the jump";
    EXPECT_GT(f.total(), before + 60.0);
    EXPECT_LT(f.totalM(), 200u);
    EXPECT_EQ(f.rejected(), DistanceFilter::kJumpSamples);
}

TEST(DistanceFilter, StandingStillAddsNothing)
{
    // A rest: the position wanders a metre or two around one spot.
    DistanceFilter f;
    uint32_t ms = 0;
    for (int s = 0; s < 600; ++s, ms += 1000) {
        const double wobble = ((s * 7) % 5 - 2) * 0.8;
        f.add(northOf(wobble), kLon0 + wobble / 1e5, ms);
    }
    EXPECT_LT(f.total(), 1.0);
}

TEST(DistanceFilter, ARacePast65KmKeepsCounting)
{
    // 70 km at 4 m/s, a position every 5 s. A 16-bit count would stop at 65535.
    DistanceFilter f;
    uint32_t ms = 0;
    for (int i = 0; i <= 3500; ++i, ms += 5000) {
        f.add(northOf(20.0 * i), kLon0, ms);
    }
    EXPECT_NEAR(static_cast<double>(f.totalM()), 70000.0, 2.0);
    EXPECT_GT(f.totalM(), 65535u);
}

TEST(DistanceFilter, TheCounterWrapping)
{
    DistanceFilter f;
    uint32_t ms = 0xFFFFF000u;
    for (int s = 0; s < 20; ++s, ms += 1000) {
        f.add(northOf(3.0 * s), kLon0, ms);
    }
    EXPECT_NEAR(f.total(), 57.0, 6.0);
    EXPECT_EQ(f.rejected(), 0u);
}

TEST(DistanceFilter, ResetStartsAgain)
{
    DistanceFilter f;
    f.add(kLat0, kLon0, 0);
    f.add(northOf(10), kLon0, 5000);
    EXPECT_GT(f.total(), 9.0);
    f.reset();
    EXPECT_EQ(f.totalM(), 0u);
    f.add(northOf(5000), kLon0, 6000);
    EXPECT_EQ(f.totalM(), 0u) << "the first position after a reset only anchors";
}

// -- A whole lap of a made-up loop ---------------------------------------------

struct Pt {
    double lat;
    double lon;
};

/// A made-up loop of about 4 km near kLat0, kLon0: 80 points on a wobbly
/// circle (three bulges), back to the start, like a park loop with bends.
std::vector<Pt> madeUpLoop()
{
    constexpr double kPi     = 3.14159265358979323846;
    constexpr int    kPoints = 80;
    constexpr double kRadius = 600.0;
    const double     mPerDegLon = kMPerDeg * std::cos(kLat0 * kPi / 180.0);
    std::vector<Pt>  route;
    for (int i = 0; i <= kPoints; ++i) {
        const double a = 2.0 * kPi * (i % kPoints) / kPoints;
        const double r = kRadius * (1.0 + 0.15 * std::sin(3.0 * a));
        route.push_back({ kLat0 + r * std::sin(a) / kMPerDeg, kLon0 + r * std::cos(a) / mPerDegLon });
    }
    return route;
}

double routeMetres(const std::vector<Pt>& route)
{
    double m = 0.0;
    for (size_t i = 1; i < route.size(); ++i) {
        m += DistanceFilter::metresBetween(route[i - 1].lat, route[i - 1].lon, route[i].lat, route[i].lon);
    }
    return m;
}

/// Positions one second apart along @p route at @p mps metres a second.
std::vector<Pt> runRoute(const std::vector<Pt>& route, double mps)
{
    std::vector<Pt> out { route.front() };
    double          since = 0.0;   // metres from the last position to the start of this segment
    for (size_t i = 1; i < route.size(); ++i) {
        const Pt     a   = route[i - 1];
        const Pt     b   = route[i];
        const double len = DistanceFilter::metresBetween(a.lat, a.lon, b.lat, b.lon);
        double       at  = mps - since;
        while (at <= len) {
            const double k = len > 0.0 ? at / len : 0.0;
            out.push_back({ a.lat + (b.lat - a.lat) * k, a.lon + (b.lon - a.lon) * k });
            at += mps;
        }
        since = len - (at - mps);
    }
    out.push_back(route.back());
    return out;
}

double replay(const std::vector<Pt>& track)
{
    DistanceFilter f;
    for (size_t s = 0; s < track.size(); ++s) {
        f.add(track[s].lat, track[s].lon, static_cast<uint32_t>(s * 1000u));
    }
    return f.total();
}

TEST(MadeUpLoop, OneLapAtRunningAndWalkingPace)
{
    const std::vector<Pt> route = madeUpLoop();
    ASSERT_EQ(route.size(), 81u) << "80 points and back to the start";
    const double routeM = routeMetres(route);
    EXPECT_GT(routeM, 3800.0);
    EXPECT_LT(routeM, 4300.0);

    EXPECT_NEAR(replay(runRoute(route, 3.0)), routeM, routeM * 0.01) << "running, 3 m/s";
    EXPECT_NEAR(replay(runRoute(route, 1.2)), routeM, routeM * 0.01) << "walking, 1.2 m/s";
}

TEST(MadeUpLoop, StopAndGo)
{
    // A minute standing at every tenth of the lap: the stops add nothing.
    const std::vector<Pt> route = madeUpLoop();
    const std::vector<Pt> run   = runRoute(route, 3.0);
    std::vector<Pt>       track;
    for (size_t s = 0; s < run.size(); ++s) {
        track.push_back(run[s]);
        if (s % (run.size() / 10) == 0) {
            track.insert(track.end(), 60, run[s]);
        }
    }
    const double routeM = routeMetres(route);
    EXPECT_NEAR(replay(track), routeM, routeM * 0.01);
}

TEST(MadeUpLoop, WithGpsNoiseReported)
{
    // GPS positions wander a few metres even while running. The error drifts
    // (it is much the same from one second to the next), so it is made here
    // as a slow drift of about 3 m, not fresh noise every second. Reported,
    // not asserted.
    const std::vector<Pt> route  = madeUpLoop();
    const double          routeM = routeMetres(route);
    std::mt19937          rng(55);
    const double          keep = 0.95;   // how much of the error carries to the next second
    std::normal_distribution<double> step(0.0, 3.0 * std::sqrt(1.0 - keep * keep));
    std::vector<Pt>       track      = runRoute(route, 3.0);
    const double          mPerDegLon = kMPerDeg * std::cos(route.front().lat * 3.14159265358979323846 / 180.0);
    double                en = 0.0, ee = 0.0;
    for (Pt& p : track) {
        en = keep * en + step(rng);
        ee = keep * ee + step(rng);
        p.lat += en / kMPerDeg;
        p.lon += ee / mPerDegLon;
    }
    const double got = replay(track);
    std::printf("[ report   ] Lap with GPS error drifting about 3 m: %.0f m for %.0f m (%+.1f%%)\n", got,
                routeM, 100.0 * (got - routeM) / routeM);
    EXPECT_GT(got, routeM * 0.95);
    EXPECT_LT(got, routeM * 1.5);
}

} // namespace
