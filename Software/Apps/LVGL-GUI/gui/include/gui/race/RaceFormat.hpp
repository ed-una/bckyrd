/**
 ******************************************************************************
 * @file    RaceFormat.hpp
 * @brief   Turns race numbers into the text the screens print. No LVGL, so
 *          the host glyph test measures exactly what the watch shows.
 *
 * Every function writes a terminated string into @p out (at most @p n bytes,
 * cut short if it does not fit) and returns @p out.
 ******************************************************************************
 */

#ifndef RACE_FORMAT_HPP
#define RACE_FORMAT_HPP

#include <cstddef>
#include <cstdint>

#include "gui/race/RaceView.hpp"

namespace RaceFormat
{

/// "7:05" under an hour, "1:02:03" from an hour.
char* duration(char* out, size_t n, uint32_t sec);

/// Always hours: "0:52:10", "24:31:06". For race totals.
char* hours(char* out, size_t n, uint32_t sec);

/// The number only, two decimals: "6.71", "248.12" (km or mi).
char* distance(char* out, size_t n, uint32_t metres, bool imperial);

/// "km" or "mi".
const char* unit(bool imperial);

/// "/km" or "/mi".
const char* perUnit(bool imperial);

/// Distance with its unit: "6.71 km", "4.17 mi".
char* distanceUnit(char* out, size_t n, uint32_t metres, bool imperial);

/// Metres left to the end of the lap: "2496 m" (km), "1.55 mi" (miles).
char* distanceLeft(char* out, size_t n, uint32_t metres, bool imperial);

/// Left to the end of the lap, the number only: "2496" (metres) or "1.55" (miles).
char* distanceLeftValue(char* out, size_t n, uint32_t metres, bool imperial);

/// Time of day without the 12-hour suffix: "07:00", or "7:00".
char* clockDigits(char* out, size_t n, uint16_t minutes, bool h12);

/// "AM" or "PM" on a 12-hour watch, else "".
const char* meridiem(uint16_t minutes, bool h12);

/// Pace per km or per mile, "7:28"; the no-value mark for 0 or over 59:59.
char* pace(char* out, size_t n, uint32_t secPerKm, bool imperial);

/// Time of day: "07:00", or "7:00 AM" on a 12-hour watch.
char* timeOfDay(char* out, size_t n, uint16_t minutes, bool h12);

/// "Start every" value: "60 min" ("3 min" in the test build).
char* yardTime(char* out, size_t n, uint16_t minutes);

/// "Race length": "No limit", "24 h" (or "9 min", under an hour).
char* raceLength(char* out, size_t n, uint16_t raceMin);
/// "24 laps", "1 lap".
char* lapCount(char* out, size_t n, uint32_t laps);

/// Home's race line: "60 min, 6.71 km", and the race length when there is
/// one, with the lap distance to one decimal so the line stays clear of the
/// hint arcs: "60 min, 4 km, 24 h", "45 min, 4.2 mi, 48 h".
char* setupLine(char* out, size_t n, const Race::Setup& setup);

/// Home's last race line: "Last: 37 laps, OUT", "Last: 24 laps".
char* lastRaceLine(char* out, size_t n, const Race::Summary& s);

/// The lap pill: "LAP 37".
char* yardLabel(char* out, size_t n, uint16_t yard);

/// "Lap 38".
char* yardTitle(char* out, size_t n, uint16_t yard);

/// Race resumed: "Lap 37, 47:21 left".
char* resumedLine(char* out, size_t n, uint16_t yard, uint32_t secLeft);

/// "Need 7:28 /km".
char* needLine(char* out, size_t n, uint32_t secPerKm, bool imperial);

/// "Rest 7:50".
char* restLine(char* out, size_t n, uint32_t sec);

/// The lap list header: "LAP 12 OF 37".
char* lapHeader(char* out, size_t n, uint16_t yard, uint16_t count);

/// A heart rate, "187", or the no-value mark for 0.
char* heartRate(char* out, size_t n, uint16_t bpm);

/// Undo pill: "Undo 8 s".
char* undo(char* out, size_t n, uint8_t sec);

/// Summary status: "FINISHED" or "OUT AT LAP 38".
char* status(char* out, size_t n, const Race::Summary& s);

/// "Bell 08:00": when the next lap starts.
char* bellAt(char* out, size_t n, uint16_t minutes, bool h12);

/// Date: "5 Dec".
char* date(char* out, size_t n, uint16_t day, uint8_t month);

} // namespace RaceFormat

#endif // RACE_FORMAT_HPP
