/**
 ******************************************************************************
 * @file    RaceSettings.hpp
 * @brief   The race settings' values, in the order R1 cycles them, and the
 *          check a loaded settings file goes through. Pure C++.
 ******************************************************************************
 */

#ifndef RACE_SETTINGS_HPP
#define RACE_SETTINGS_HPP

#include <cstddef>
#include <cstdint>

#include "RaceTypes.hpp"

namespace RaceSettings
{

/// "Start every", minutes. The test build adds 3 minutes at the end.
#ifdef BCKYRD_TEST_YARDS
inline constexpr uint16_t kYardMins[] = { 60, 45, 30, 20, 15, 3 };
#else
inline constexpr uint16_t kYardMins[] = { 60, 45, 30, 20, 15 };
#endif

/// "Lap distance", metres: the official yard (4.1667 mi), then round
/// kilometres, then 1 and 2 miles (1.61 and 3.22 km).
inline constexpr uint32_t kLoopsM[] = { 6706, 4000, 5000, 8000, 10000, 1000, 1609, 2000, 3000, 3219 };

/// "Race length", minutes; 0 is No limit. Each divides evenly by every "Start
/// every". The test build adds 9 minutes at the end: three 3 minute laps.
#ifdef BCKYRD_TEST_YARDS
inline constexpr uint16_t kRaceMins[] = { 0, 6 * 60, 12 * 60, 24 * 60, 36 * 60, 48 * 60, 9 };
#else
inline constexpr uint16_t kRaceMins[] = { 0, 6 * 60, 12 * 60, 24 * 60, 36 * 60, 48 * 60 };
#endif

/// The value after @p now; the first if @p now is not in the list.
uint16_t nextYardMin(uint16_t now);
uint16_t nextRaceMin(uint16_t now);
uint32_t nextLoopM(uint32_t now);

bool validYardMin(uint16_t min);
bool validRaceMin(uint16_t min);
bool validLoopM(uint32_t m);

/// The race's last lap: the number of whole laps of @p yardMin that fit in
/// @p raceMin (at least one), or 0 for No limit.
uint32_t lastLap(uint16_t raceMin, uint16_t yardMin);

/// Put anything out of range back to its default.
void sanitize(Race::Setup& setup);

/// The units in force: the runner's choice once made, else the watch's.
void applyWatchUnits(Race::Setup& setup, bool watchImperial);

} // namespace RaceSettings

#endif // RACE_SETTINGS_HPP
