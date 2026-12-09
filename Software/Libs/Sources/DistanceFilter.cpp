/**
 ******************************************************************************
 * @file    DistanceFilter.cpp
 * @brief   The race's distance from GPS positions (see DistanceFilter.hpp).
 ******************************************************************************
 */

#include "DistanceFilter.hpp"

#include <cmath>

namespace Backyard
{

namespace
{
constexpr double kEarthRadiusM = 6371008.8;
constexpr double kPi           = 3.14159265358979323846;

double rad(double deg)
{
    return deg * kPi / 180.0;
}
} // namespace

double DistanceFilter::metresBetween(double lat1, double lon1, double lat2, double lon2)
{
    // Haversine: good to well under a metre at these distances.
    const double dLat = rad(lat2 - lat1);
    const double dLon = rad(lon2 - lon1);
    const double a    = std::sin(dLat / 2) * std::sin(dLat / 2)
                   + std::cos(rad(lat1)) * std::cos(rad(lat2)) * std::sin(dLon / 2) * std::sin(dLon / 2);
    return 2.0 * kEarthRadiusM * std::atan2(std::sqrt(a), std::sqrt(1.0 - a));
}

void DistanceFilter::reset()
{
    *this = DistanceFilter{};
}

double DistanceFilter::add(double lat, double lon, uint32_t ms)
{
    const Point p { lat, lon, ms };
    if (!mHasLast) {
        mHasLast = true;
        mLast    = p;
        mCounted = p;
        return 0.0;
    }

    // The step from the last accepted position, and the speed it implies.
    const uint32_t dtMs = static_cast<uint32_t>(ms - mLast.ms);
    if (dtMs == 0) {
        return 0.0;
    }
    const double step  = metresBetween(mLast.lat, mLast.lon, lat, lon);
    const double speed = step * 1000.0 / dtMs;
    if (speed > kMaxSpeed) {
        ++mRejected;
        if (++mTooFast >= kJumpSamples) {
            // Not a stray position: the GPS is somewhere else now. Start from
            // here, counting nothing for the jump.
            mTooFast = 0;
            mLast    = p;
            mCounted = p;
        }
        return 0.0;
    }
    mTooFast = 0;
    mLast    = p;

    // Count only real movement: once the position is kMinStepM from the last
    // one counted.
    const double moved = metresBetween(mCounted.lat, mCounted.lon, lat, lon);
    if (moved < kMinStepM) {
        return 0.0;
    }
    mCounted = p;
    mTotal += moved;
    return moved;
}

uint32_t DistanceFilter::totalM() const
{
    const double m = mTotal + 0.5;
    return m >= 4294967295.0 ? 0xFFFFFFFFu : static_cast<uint32_t>(m);
}

} // namespace Backyard
