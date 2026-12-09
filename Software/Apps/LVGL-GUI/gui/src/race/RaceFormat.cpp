/**
 ******************************************************************************
 * @file    RaceFormat.cpp
 * @brief   Race numbers to text (see the header).
 ******************************************************************************
 */

#include "gui/race/RaceFormat.hpp"

#include <cstdio>

#include "gui/race/RaceStrings.hpp"

namespace RaceFormat
{
namespace
{

constexpr double kMetresPerMile = 1609.344;

/// Hundredths of a km or a mile, rounded.
uint32_t hundredths(uint32_t metres, bool imperial)
{
    const double v = imperial ? metres / kMetresPerMile * 100.0 : metres / 10.0;
    return static_cast<uint32_t>(v + 0.5);
}

/// Tenths of a km or a mile, rounded.
uint32_t tenths(uint32_t metres, bool imperial)
{
    const double v = imperial ? metres / kMetresPerMile * 10.0 : metres / 100.0;
    return static_cast<uint32_t>(v + 0.5);
}

/// The lap distance in the setup line with a race length, kept short to
/// stay clear of the hint arcs: one decimal, none on a whole number
/// ("4 km", "6.7 km", "4.2 mi").
char* shortDistance(char* out, size_t n, uint32_t metres, bool imperial)
{
    const uint32_t t = tenths(metres, imperial);
    const char*    u = imperial ? RaceStrings::kMi : RaceStrings::kKm;
    if (t % 10u == 0) {
        std::snprintf(out, n, "%u %s", unsigned(t / 10u), u);
    } else {
        std::snprintf(out, n, "%u.%u %s", unsigned(t / 10u), unsigned(t % 10u), u);
    }
    return out;
}

const char* kMonths[12] = { "Jan", "Feb", "Mar", "Apr", "May", "Jun",
                            "Jul", "Aug", "Sep", "Oct", "Nov", "Dec" };

} // namespace

char* duration(char* out, size_t n, uint32_t sec)
{
    const uint32_t h = sec / 3600u;
    const uint32_t m = (sec / 60u) % 60u;
    const uint32_t s = sec % 60u;
    if (h > 0) {
        std::snprintf(out, n, "%u:%02u:%02u", unsigned(h), unsigned(m), unsigned(s));
    } else {
        std::snprintf(out, n, "%u:%02u", unsigned(m), unsigned(s));
    }
    return out;
}

char* hours(char* out, size_t n, uint32_t sec)
{
    std::snprintf(out, n, "%u:%02u:%02u", unsigned(sec / 3600u), unsigned((sec / 60u) % 60u),
                  unsigned(sec % 60u));
    return out;
}

char* distance(char* out, size_t n, uint32_t metres, bool imperial)
{
    const uint32_t c = hundredths(metres, imperial);
    std::snprintf(out, n, "%u.%02u", unsigned(c / 100u), unsigned(c % 100u));
    return out;
}

const char* unit(bool imperial)
{
    return imperial ? RaceStrings::kMi : RaceStrings::kKm;
}

const char* perUnit(bool imperial)
{
    return imperial ? RaceStrings::kPerMi : RaceStrings::kPerKm;
}

char* distanceUnit(char* out, size_t n, uint32_t metres, bool imperial)
{
    char num[16];
    distance(num, sizeof(num), metres, imperial);
    std::snprintf(out, n, "%s %s", num, unit(imperial));
    return out;
}

char* distanceLeft(char* out, size_t n, uint32_t metres, bool imperial)
{
    if (imperial) {
        return distanceUnit(out, n, metres, true);
    }
    std::snprintf(out, n, "%u m", unsigned(metres));
    return out;
}

char* distanceLeftValue(char* out, size_t n, uint32_t metres, bool imperial)
{
    if (imperial) {
        return distance(out, n, metres, true);
    }
    std::snprintf(out, n, "%u", unsigned(metres));
    return out;
}

char* clockDigits(char* out, size_t n, uint16_t minutes, bool h12)
{
    const unsigned h = (minutes / 60u) % 24u;
    const unsigned m = minutes % 60u;
    if (h12) {
        std::snprintf(out, n, "%u:%02u", (h % 12u) == 0 ? 12u : h % 12u, m);
    } else {
        std::snprintf(out, n, "%02u:%02u", h, m);
    }
    return out;
}

const char* meridiem(uint16_t minutes, bool h12)
{
    if (!h12) {
        return "";
    }
    return ((minutes / 60u) % 24u) < 12u ? "AM" : "PM";
}

char* pace(char* out, size_t n, uint32_t secPerKm, bool imperial)
{
    const uint32_t s = imperial ? static_cast<uint32_t>(secPerKm * (kMetresPerMile / 1000.0) + 0.5)
                                : secPerKm;
    if (s == 0 || s >= 3600u) {
        std::snprintf(out, n, "%s", RaceStrings::kNoValue);
    } else {
        std::snprintf(out, n, "%u:%02u", unsigned(s / 60u), unsigned(s % 60u));
    }
    return out;
}

char* timeOfDay(char* out, size_t n, uint16_t minutes, bool h12)
{
    const unsigned h = (minutes / 60u) % 24u;
    const unsigned m = minutes % 60u;
    if (h12) {
        const unsigned h1 = (h % 12u) == 0 ? 12u : h % 12u;
        std::snprintf(out, n, "%u:%02u %s", h1, m, h < 12u ? "AM" : "PM");
    } else {
        std::snprintf(out, n, "%02u:%02u", h, m);
    }
    return out;
}

char* yardTime(char* out, size_t n, uint16_t minutes)
{
    std::snprintf(out, n, "%u min", unsigned(minutes));
    return out;
}

char* raceLength(char* out, size_t n, uint16_t raceMin)
{
    if (raceMin == 0) {
        std::snprintf(out, n, "%s", RaceStrings::kNoLimit);
    } else if (raceMin % 60u == 0) {
        std::snprintf(out, n, "%u h", unsigned(raceMin / 60u));
    } else {
        std::snprintf(out, n, "%u min", unsigned(raceMin));
    }
    return out;
}

char* lapCount(char* out, size_t n, uint32_t laps)
{
    std::snprintf(out, n, "%u %s", unsigned(laps), laps == 1 ? RaceStrings::kLap : RaceStrings::kLaps);
    return out;
}

char* setupLine(char* out, size_t n, const Race::Setup& setup)
{
    char dist[24];
    if (setup.raceMin == 0) {
        distanceUnit(dist, sizeof(dist), setup.loopM, setup.imperial);
        std::snprintf(out, n, "%u min, %s", unsigned(setup.yardMin), dist);
    } else {
        char length[16];
        shortDistance(dist, sizeof(dist), setup.loopM, setup.imperial);
        raceLength(length, sizeof(length), setup.raceMin);
        std::snprintf(out, n, "%u min, %s, %s", unsigned(setup.yardMin), dist, length);
    }
    return out;
}

char* lastRaceLine(char* out, size_t n, const Race::Summary& s)
{
    // A race that ended without OUT needs no word after it; OUT says why.
    const char* word = s.yards == 1 ? RaceStrings::kLap : RaceStrings::kLaps;
    if (s.out) {
        std::snprintf(out, n, "Last: %u %s, %s", unsigned(s.yards), word, RaceStrings::kOut);
    } else {
        std::snprintf(out, n, "Last: %u %s", unsigned(s.yards), word);
    }
    return out;
}

char* yardLabel(char* out, size_t n, uint16_t yard)
{
    std::snprintf(out, n, "LAP %u", unsigned(yard));
    return out;
}

char* yardTitle(char* out, size_t n, uint16_t yard)
{
    std::snprintf(out, n, "Lap %u", unsigned(yard));
    return out;
}

char* resumedLine(char* out, size_t n, uint16_t yard, uint32_t secLeft)
{
    char t[16];
    duration(t, sizeof(t), secLeft);
    std::snprintf(out, n, "Lap %u, %s left", unsigned(yard), t);
    return out;
}

char* needLine(char* out, size_t n, uint32_t secPerKm, bool imperial)
{
    char p[16];
    pace(p, sizeof(p), secPerKm, imperial);
    std::snprintf(out, n, "%s %s %s", RaceStrings::kNeed, p, perUnit(imperial));
    return out;
}

char* restLine(char* out, size_t n, uint32_t sec)
{
    char t[16];
    duration(t, sizeof(t), sec);
    std::snprintf(out, n, "%s %s", RaceStrings::kRestLabel, t);
    return out;
}

char* lapHeader(char* out, size_t n, uint16_t yard, uint16_t count)
{
    std::snprintf(out, n, "LAP %u OF %u", unsigned(yard), unsigned(count));
    return out;
}

char* heartRate(char* out, size_t n, uint16_t bpm)
{
    if (bpm == 0) {
        std::snprintf(out, n, "%s", RaceStrings::kNoValue);
    } else {
        std::snprintf(out, n, "%u", unsigned(bpm));
    }
    return out;
}

char* undo(char* out, size_t n, uint8_t sec)
{
    std::snprintf(out, n, "Undo %u s", unsigned(sec));
    return out;
}

char* status(char* out, size_t n, const Race::Summary& s)
{
    if (s.out) {
        std::snprintf(out, n, "OUT AT LAP %u", unsigned(s.yards + 1u));
    } else {
        std::snprintf(out, n, "%s", RaceStrings::kFinished);
    }
    return out;
}

char* bellAt(char* out, size_t n, uint16_t minutes, bool h12)
{
    char t[16];
    timeOfDay(t, sizeof(t), minutes, h12);
    std::snprintf(out, n, "Bell %s", t);
    return out;
}

char* date(char* out, size_t n, uint16_t day, uint8_t month)
{
    const char* m = (month >= 1 && month <= 12) ? kMonths[month - 1] : "";
    std::snprintf(out, n, "%u %s", unsigned(day), m);
    return out;
}

} // namespace RaceFormat
