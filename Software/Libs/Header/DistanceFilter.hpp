/**
 ******************************************************************************
 * @file    DistanceFilter.hpp
 * @brief   The race's distance from GPS positions, with the jumps taken out.
 *          Pure C++, no kernel.
 *
 * Without a filter a lap can close "at distance" after 30 s with 65 km on it: the
 * GPS position jumped, the jump counted as distance, and a 16-bit metre
 * count stopped at its top. Here:
 *  - a step from one position to the next that would need more than
 *    kMaxSpeed (8 m/s, faster than anyone runs a backyard lap) is ignored;
 *  - if the positions stay "too fast" for kJumpSamples in a row, the GPS
 *    really has moved (a new fix far away), so the filter starts again from
 *    there without counting the jump;
 *  - standing still adds nothing: a position counts only once it is
 *    kMinStepM from the last one counted, so GPS wander in a rest stays out;
 *  - the total is metres in 32 bits (4 million km).
 ******************************************************************************
 */

#ifndef DISTANCE_FILTER_HPP
#define DISTANCE_FILTER_HPP

#include <cstdint>

namespace Backyard
{

class DistanceFilter
{
public:
    static constexpr double   kMaxSpeed    = 8.0;   ///< m/s
    static constexpr double   kMinStepM    = 5.0;   ///< metres
    static constexpr uint32_t kJumpSamples = 3;

    /// The earliest a lap of @p loopM could be finished, in seconds: at
    /// kMaxSpeed all the way.
    static uint32_t earliestSec(uint32_t loopM)
    {
        return static_cast<uint32_t>((static_cast<uint64_t>(loopM) * 1000u + 7999u) / 8000u);
    }

    /// The distance in metres between two positions (degrees).
    static double metresBetween(double lat1, double lon1, double lat2, double lon2);

    void reset();
    /// A position with a fix at @p ms (milliseconds, any steady counter).
    /// Returns the metres it added.
    double add(double lat, double lon, uint32_t ms);

    /// Metres so far, 32-bit.
    uint32_t totalM() const;
    double   total() const { return mTotal; }
    /// Steps ignored as jumps, for the log.
    uint32_t rejected() const { return mRejected; }

private:
    struct Point {
        double   lat = 0.0;
        double   lon = 0.0;
        uint32_t ms  = 0;
    };

    bool     mHasLast  = false;
    Point    mLast;               ///< the last position accepted
    Point    mCounted;            ///< the last position counted into the total
    double   mTotal    = 0.0;
    uint32_t mTooFast  = 0;       ///< "too fast" positions in a row
    uint32_t mRejected = 0;
};

} // namespace Backyard

#endif // DISTANCE_FILTER_HPP
