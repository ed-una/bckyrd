/**
 ******************************************************************************
 * @file    RaceSettings.cpp
 * @brief   The race settings' values and checks (see RaceSettings.hpp).
 ******************************************************************************
 */

#include "RaceSettings.hpp"

namespace RaceSettings
{

namespace
{
template <typename T, size_t N>
T next(const T (&list)[N], T now)
{
    for (size_t i = 0; i < N; ++i) {
        if (list[i] == now) {
            return list[(i + 1) % N];
        }
    }
    return list[0];
}

template <typename T, size_t N>
bool contains(const T (&list)[N], T v)
{
    for (size_t i = 0; i < N; ++i) {
        if (list[i] == v) {
            return true;
        }
    }
    return false;
}
} // namespace

uint16_t nextYardMin(uint16_t now)
{
    return next(kYardMins, now);
}

uint16_t nextRaceMin(uint16_t now)
{
    return next(kRaceMins, now);
}

uint32_t nextLoopM(uint32_t now)
{
    return next(kLoopsM, now);
}

bool validYardMin(uint16_t min)
{
    return contains(kYardMins, min);
}

bool validRaceMin(uint16_t min)
{
    return contains(kRaceMins, min);
}

uint32_t lastLap(uint16_t raceMin, uint16_t yardMin)
{
    if (raceMin == 0 || yardMin == 0) {
        return 0;
    }
    const uint32_t laps = static_cast<uint32_t>(raceMin) / yardMin;
    return laps > 0 ? laps : 1;
}

bool validLoopM(uint32_t m)
{
    return contains(kLoopsM, m);
}

void sanitize(Race::Setup& setup)
{
    const Race::Setup defaults;
    if (!validYardMin(setup.yardMin)) {
        setup.yardMin = defaults.yardMin;
    }
    if (!validRaceMin(setup.raceMin)) {
        setup.raceMin = defaults.raceMin;
    }
    if (!validLoopM(setup.loopM)) {
        setup.loopM = defaults.loopM;
    }
    if (setup.lapClose != Race::LapClose::Button && setup.lapClose != Race::LapClose::AtDistance) {
        setup.lapClose = defaults.lapClose;
    }
}

void applyWatchUnits(Race::Setup& setup, bool watchImperial)
{
    if (!setup.unitsSet) {
        setup.imperial = watchImperial;
    }
}

} // namespace RaceSettings
