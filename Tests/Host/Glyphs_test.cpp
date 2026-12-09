/**
 * @file    Glyphs_test.cpp
 * @brief   Every piece of text on screen fits where it is drawn, measured with
 *          the glyph widths of the font file the watch uses.
 *
 * Each BCKYRD screen adds its strings here as it is built,
 * in every form they can take (km and miles, the longest numbers), with the
 * face and the width the screen gives them. A string with a character its
 * face lacks fails too, which matters for the big number faces: they carry
 * only the glyphs listed in assets/gen_assets.py.
 */

#include <gtest/gtest.h>

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <initializer_list>
#include <string>
#include <vector>

#include "FontMetrics.hpp"
#include "gui/Strings.hpp"
#include "gui/race/RaceFormat.hpp"
#include "gui/race/RaceLayout.hpp"
#include "gui/race/RaceStrings.hpp"

namespace {

// The type scale's faces, as Theme::font(Theme::Type) returns them.
constexpr const char* kHeader  = "poppins_regular_14";
constexpr const char* kCaption = "poppins_regular_16";
constexpr const char* kBody    = "poppins_medium_18";
constexpr const char* kChoice  = "poppins_semibold_20";
constexpr const char* kAction  = "poppins_semibold_25";
constexpr const char* kTitle   = "poppins_semibold_30";
constexpr const char* kBig     = "poppins_semibold_40";
constexpr const char* kHuge    = "poppins_semibold_60";

// Ui::Header: 140 px wide, capitals, 1 px letter spacing where they fit.
constexpr int kHeaderWidth       = 140;
constexpr int kHeaderLetterSpace = 1;

std::string upper(const char* text)
{
    std::string s(text);
    for (char& c : s) {
        c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    }
    return s;
}

// -- The measuring itself ------------------------------------------------------------

TEST(FontMetrics, MatchTheFontFile)
{
    const FontMetrics body = FontMetrics::load(kBody);
    ASSERT_EQ(body.firstChar, 0x20);
    EXPECT_EQ(body.width(" "), 5);   // adv_w 75/16 rounds to 5
    for (char c = 0x20; c < 0x7F; ++c) {
        EXPECT_TRUE(body.has(c)) << "'" << c << "'";
    }
}

TEST(FontMetrics, LetterSpacingGoesBetweenCharactersOnly)
{
    const FontMetrics header = FontMetrics::load(kHeader);
    EXPECT_EQ(header.width("AB", 1), header.width("A") + header.width("B") + 1);
    EXPECT_EQ(header.width("A", 1), header.width("A"));
}

TEST(FontMetrics, ReadsTheSparseRangeOfTheBigFaces)
{
    // SemiBold 60 keeps digits, space, "." and ":" in its first range and a
    // few letters (A, D, E, G, I, M, N, O, P, T, U, e, n, p) in a sparse
    // second one.
    const FontMetrics huge = FontMetrics::load(kHuge);
    EXPECT_EQ(huge.glyphIds.at('A'), 28);
    EXPECT_EQ(huge.glyphIds.at('p'), 41);
    for (const char* c = "0123456789:. ADEGIMNOPTUenp"; *c != '\0'; ++c) {
        EXPECT_TRUE(huge.has(*c)) << "'" << *c << "'";
    }
    EXPECT_FALSE(huge.has('B')) << "not in the face: it must not be measured as another glyph";
    EXPECT_GT(huge.width("00:00"), huge.width("0:00"));

    // SemiBold 40 adds i, k and m ("400 m", "1.25 km") in a range from i to
    // m whose gaps (j, l) are marked as missing.
    const FontMetrics big = FontMetrics::load(kBig);
    EXPECT_TRUE(big.has('i'));
    EXPECT_TRUE(big.has('k'));
    EXPECT_TRUE(big.has('m'));
    EXPECT_FALSE(big.has('j'));
    EXPECT_FALSE(big.has('l'));
    EXPECT_EQ(big.glyphIds.at('m'), 30);
}

TEST(FontMetrics, EveryFaceOfTheTypeScaleLoads)
{
    for (const char* name : { kHeader, kCaption, kBody, kChoice, kAction, kTitle }) {
        const FontMetrics f = FontMetrics::load(name);
        for (char c = 0x20; c < 0x7F; ++c) {
            EXPECT_TRUE(f.has(c)) << name << " '" << c << "'";
        }
    }
    for (const char* name : { kBig, kHuge }) {
        const FontMetrics f = FontMetrics::load(name);
        for (const char* c = "0123456789: "; *c != '\0'; ++c) {
            EXPECT_TRUE(f.has(*c)) << name << " '" << *c << "'";
        }
    }
}

// -- BCKYRD's strings ------------------------------------------------------------------

TEST(Strings, TheAppNameFitsTheHeader)
{
    const FontMetrics header = FontMetrics::load(kHeader);
    const std::string name   = upper(Strings::kAppNameUc);
    EXPECT_EQ(name, "BCKYRD");
    EXPECT_LE(header.width(name.c_str(), kHeaderLetterSpace), kHeaderWidth) << name;
}

// -- The race screens ---------------------------------------------------------------------
//
// Each check names the face and the box the screen draws the text in, from
// RaceLayout.hpp or the screen's own constants, with the longest values a race
// can produce: three-digit lap counts, 59:59, 12-hour times, km and miles.

namespace S = RaceStrings;
namespace L = RaceLayout;
namespace F = RaceFormat;

// The worst cases the samples use.
constexpr uint16_t kManyYards = 125;          // past the world record
constexpr uint32_t kLongest   = 59 * 60 + 59; // the longest time a 60 minute yard shows
constexpr uint16_t kNoon      = 12 * 60 + 55; // "12:55 PM", the widest 12-hour time
constexpr uint16_t kLateEve   = 23 * 60 + 55; // "23:55"

const FontMetrics& face(const char* name)
{
    static std::vector<FontMetrics> cache;
    for (const FontMetrics& f : cache) {
        if (f.name == name) {
            return f;
        }
    }
    cache.reserve(16);
    cache.push_back(FontMetrics::load(name));
    return cache.back();
}

int widthOf(const char* faceName, const std::string& text, int letterSpace = 0)
{
    return face(faceName).width(text.c_str(), letterSpace);
}

void expectFits(const char* faceName, const std::string& text, int box)
{
    const int w = widthOf(faceName, text);
    EXPECT_LE(w, box) << faceName << " \"" << text << "\" is " << w << " px in a " << box << " px box";
}

/// Theme::fitTitle: Title, else Action, else Choice. It must fit the last.
void expectFitsTitle(const std::string& text, int box)
{
    expectFits(kChoice, text, box);
}

/// Ui::Header: capitals, spaced where they fit, unspaced otherwise.
void expectHeader(const std::string& text)
{
    expectFits(kHeader, upper(text.c_str()), L::kHeaderW);
}

/// A name in Body on the left and its value in Choice on the right, with at
/// least 6 px between them.
void expectRow(const char* label, const std::string& value, int box)
{
    const int w = widthOf(kBody, label) + 6 + widthOf(kChoice, value);
    EXPECT_LE(w, box) << "\"" << label << "\" + \"" << value << "\" is " << w << " px in " << box;
}

/// The half width of a band of rows inside a circle, as the screens work it out.
int halfWidth(int y0, int y1, int inside, int cap)
{
    const int dy = std::max(std::abs(y0 - 120), std::abs(y1 - 120));
    if (dy >= inside) {
        return 0;
    }
    return std::min(static_cast<int>(std::sqrt(static_cast<double>(inside * inside - dy * dy))), cap);
}

// Shorthands that turn a RaceFormat call into a string.
#define FMT(call)                                                                                  \
    ([&] {                                                                                         \
        char b[64];                                                                                \
        F::call;                                                                                   \
        return std::string(b);                                                                     \
    }())

std::string printf1(const char* format, unsigned value)
{
    char b[64];
    std::snprintf(b, sizeof(b), format, value);
    return b;
}

Race::Summary longestSummary(bool out)
{
    Race::Summary s;
    s.yards    = kManyYards;
    s.extra    = 3;
    s.out      = out;
    s.totalSec = 125u * 3600u;
    s.totalM   = 125u * 6706u;
    s.bestSec  = 44 * 60 + 8;
    s.avgSec   = kLongest;
    s.avgHr    = 188;
    s.day      = 28;
    s.month    = 12;
    return s;
}

TEST(RaceStrings, Headers)
{
    for (const char* h : { S::kAppName, S::kSettingsHeader, S::kNewRaceHeader, S::kStartAtHeader,
                           S::kStartsInHeader, S::kBellIn, S::kRaceHeader, S::kSummaryHeader,
                           S::kColoursHeader, S::kThisLap }) {
        expectHeader(h);
    }
    // "LAST RACE, 28 SEP": every month, a two-digit day.
    for (uint8_t m = 1; m <= 12; ++m) {
        std::string d = FMT(date(b, sizeof(b), 28, m));
        expectHeader(std::string(S::kLastRaceHeader) + ", " + d);
    }
    expectHeader(FMT(lapHeader(b, sizeof(b), kManyYards, kManyYards)));
}

TEST(RaceStrings, WheelItemsAndTheirHints)
{
    for (const char* item : { S::kStartRace, S::kLastRace, S::kSettings, S::kStartEvery, S::kRaceLength,
                              S::kLapDistance,
                              S::kLapClose, S::kGps, S::kGpsInRests, S::kVibration, S::kSound,
                              S::kWarnings, S::kUnits, S::kRunAlerts, S::kStartNow, S::kNextHour,
                              S::kSetTime, S::kResume, S::kStillIn, S::kEndAndSave, S::kDiscard }) {
        expectFitsTitle(item, L::kLensW);
        // The other items show in Body, as wide as the lens.
        expectFits(kBody, item, L::kLensW);
    }
    std::vector<std::string> tips = { S::kButtonOnly, S::kAtDistance, S::kOn, S::kOff, S::kUnitsKm,
                                      S::kUnitsMi, S::kPaceAndHr, S::kTestLap, S::kAtTheBell,
                                      S::kPickATime, S::kNoLimit, S::kTestRace };
    for (int min : { 3, 60, 120 }) {
        tips.push_back(FMT(yardTime(b, sizeof(b), static_cast<uint16_t>(min))));
    }
    // Race length: every value, the test build's 9 minutes too.
    for (int min : { 0, 6 * 60, 12 * 60, 24 * 60, 36 * 60, 48 * 60, 9 }) {
        tips.push_back(FMT(raceLength(b, sizeof(b), static_cast<uint16_t>(min))));
    }
    for (bool imp : { false, true }) {
        tips.push_back(FMT(distanceUnit(b, sizeof(b), 6706, imp)));
    }
    for (bool h12 : { false, true }) {
        tips.push_back(FMT(bellAt(b, sizeof(b), kNoon, h12)));
        tips.push_back(FMT(bellAt(b, sizeof(b), kLateEve, h12)));
    }
    for (const std::string& t : tips) {
        expectFits(kBody, t, L::kTipW);
    }
}

TEST(RaceStrings, CaptionLines)
{
    std::vector<std::string> lines = { S::kNoRaces, S::kR1Changes, S::kSetStart, S::kClockRuns,
                                       S::kClockKept };
    // The setup line, in its own narrower box clear of the hint arcs.
    std::vector<std::string> setupLines;
    for (bool imp : { false, true }) {
        for (int min : { 3, 60, 120 }) {
            Race::Setup setup;
            setup.yardMin  = static_cast<uint16_t>(min);
            setup.imperial = imp;
            setupLines.push_back(FMT(setupLine(b, sizeof(b), setup)));
        }
    }
    // Every Start every, Lap distance and Race length, in km and miles: with
    // No limit ("45 min, 10.00 km") and with a race length ("45 min, 6.7 km,
    // 48 h", the widest). The test build's 9 minute race is three 3 minute
    // laps, so it is measured with those ("3 min, 6.7 km, 9 min"); with longer
    // laps in the test build its line can run over.
    for (bool imp : { false, true }) {
        for (int min : { 60, 45, 30, 20, 15, 3 }) {
            for (int loop : { 6706, 4000, 5000, 8000, 10000, 1000, 1609, 2000, 3000, 3219 }) {
                for (int race : { 0, 6 * 60, 12 * 60, 24 * 60, 36 * 60, 48 * 60, 9 }) {
                    if (race == 9 && min != 3) {
                        continue;
                    }
                    Race::Setup setup;
                    setup.yardMin  = static_cast<uint16_t>(min);
                    setup.loopM    = static_cast<uint32_t>(loop);
                    setup.raceMin  = static_cast<uint16_t>(race);
                    setup.imperial = imp;
                    setupLines.push_back(FMT(setupLine(b, sizeof(b), setup)));
                }
            }
        }
    }
    for (const std::string& l : setupLines) {
        expectFits(kCaption, l, L::kSetupLineW);
    }
    for (bool out : { false, true }) {
        Race::Summary s = longestSummary(out);
        lines.push_back(FMT(lastRaceLine(b, sizeof(b), s)));
        // 48 hours of 15 minute laps, and the most laps the list keeps.
        for (int yards : { 192, 300 }) {
            s.yards = static_cast<uint16_t>(yards);
            lines.push_back(FMT(lastRaceLine(b, sizeof(b), s)));
        }
    }
    for (const std::string& l : lines) {
        expectFits(kCaption, l, L::kLineW);
    }
}

TEST(RaceStrings, StartTimePickerAndWaiting)
{
    for (bool h12 : { false, true }) {
        for (uint16_t t : { kNoon, kLateEve, uint16_t(7 * 60) }) {
            // The times above and below the picker, Body in 120.
            expectFits(kBody, FMT(timeOfDay(b, sizeof(b), t, h12)), 120);
            // The time in Huge, "AM"/"PM" in Choice 6 px after it.
            const std::string digits = FMT(clockDigits(b, sizeof(b), t, h12));
            const char* suffix       = F::meridiem(t, h12);
            int w                    = widthOf(kHuge, digits);
            if (*suffix != '\0') {
                w += 6 + widthOf(kChoice, suffix);
            }
            EXPECT_LE(w, L::kPickerW) << digits << " " << suffix;
            // Waiting: "Bell 12:55 PM" in Choice.
            expectFits(kChoice, FMT(bellAt(b, sizeof(b), t, h12)), L::kMomentSubW);
        }
    }
    // Waiting's count down: Huge up to an hour, Big past it (fitFont).
    expectFits(kHuge, FMT(duration(b, sizeof(b), kLongest)), L::kHeroW);
    expectFits(kBig, FMT(duration(b, sizeof(b), 23 * 3600 + kLongest)), L::kHeroW);
}

TEST(RaceStrings, RunAndRest)
{
    // The hero and the lap pill.
    expectFits(kHuge, FMT(duration(b, sizeof(b), kLongest)), L::kHeroW);
    for (const std::string& pill :
         { FMT(yardLabel(b, sizeof(b), kManyYards)), std::string(S::kRest), std::string(S::kUnofficial) }) {
        // Theme::fitFont: Choice, else Caption, inside the pill's rounded ends.
        expectFits(kCaption, pill, L::kYardPillW - 12);
    }
    expectFits(kChoice, FMT(yardLabel(b, sizeof(b), kManyYards)), L::kYardPillW - 12);
    expectFits(kChoice, S::kRest, L::kYardPillW - 12);

    // Row 1: labels in Header, values in Action.
    for (const char* label : { S::kNeedLabel, S::kPaceLabel, S::kLapsLabel, S::kLastLabel }) {
        expectFits(kHeader, label, L::kCellW);
    }
    for (bool imp : { false, true }) {
        expectFits(kAction, FMT(pace(b, sizeof(b), kLongest, imp)), L::kCellW);
        expectFits(kAction, FMT(pace(b, sizeof(b), 9 * 60 + 59, imp)), L::kCellW);
    }
    expectFits(kAction, S::kNoValue, L::kCellW);
    expectFits(kAction, std::to_string(kManyYards), L::kCellW);
    expectFits(kAction, FMT(duration(b, sizeof(b), kLongest)), L::kCellW);

    // RUN's row 2: the race total across the bottom. The number in Action
    // up to 999.99 (km or miles), in Choice past it (Theme::fitFont), the
    // unit in Body after it.
    for (const char* label : { S::kTotal, S::kNoGpsLabel, S::kFindingLabel }) {
        expectFits(kHeader, label, L::kTotalW);
    }
    auto total = [](const char* numberFace, uint32_t metres, bool imp) {
        const std::string n = FMT(distance(b, sizeof(b), metres, imp));
        const int w = widthOf(numberFace, n) + L::kTotalGap + widthOf(kBody, F::unit(imp));
        EXPECT_LE(w, L::kTotalW) << numberFace << " \"" << n << " " << F::unit(imp) << "\" is " << w;
    };
    for (bool imp : { false, true }) {
        total(kAction, 248120, imp);
        total(kAction, 999990, imp);
        total(kChoice, 9999990, imp);   // 4 digits: past any record, in km or miles
    }
    expectFits(kAction, S::kNoValue, L::kTotalW);

    // REST's row 2: labels in Header, values in Choice, in the narrow cells.
    for (const char* label : { S::kHrLabel, S::kBellLabel }) {
        expectFits(kHeader, label, L::kSmallCellW);
    }
    expectFits(kChoice, FMT(heartRate(b, sizeof(b), 220)), L::kSmallCellW);
    expectFits(kChoice, S::kNoValue, L::kSmallCellW);
    expectFits(kChoice, FMT(timeOfDay(b, sizeof(b), kLateEve, false)), L::kSmallCellW);

    // The undo pill.
    expectFits(kChoice, FMT(undo(b, sizeof(b), 10)), L::kUndoPillW - 12);

    // The battery under the bottom row, in Header: its box, and inside the
    // ring (radius 101) at y 200 to 216.
    const std::string full = printf1(S::kBatteryPct, 100);
    EXPECT_EQ(full, "100%");
    expectFits(kHeader, full, L::kBatteryW);
    expectFits(kHeader, full, 2 * halfWidth(L::kBatteryY, L::kBatteryY + 16, 101, 120));
}

TEST(RaceStrings, ChargeMoments)
{
    // Title, as the Huge face has no C, H or R.
    for (const char* t : { S::kChargeIn, S::kThisRest }) {
        expectFits(kTitle, t, L::kMomentSubW);
    }
    const std::string battery = printf1(S::kBatteryLine, 100);
    EXPECT_EQ(battery, "Battery 100%");
    expectFits(kBody, battery, L::kMomentLineW);
    // The red one's three lines, in their box and clear of the hint arcs
    // (inner edge about 107 px from the centre: 104 leaves a little room),
    // each a Caption line (24 px) at its own height.
    const char* note[3] = { S::kChargeNow1, S::kChargeNow2, S::kChargeNow3 };
    for (int i = 0; i < 3; ++i) {
        const int y = L::kChargeNoteY + i * L::kChargeNotePitch;
        expectFits(kCaption, note[i], L::kChargeNoteW);
        expectFits(kCaption, note[i], 2 * halfWidth(y, y + 24, 104, 120));
    }
}

TEST(RaceStrings, Moments)
{
    // The Huge words: every letter must be in the face.
    for (const char* hero : { S::k5Min, S::k1Min, S::kGo, S::kDone, S::kOut, "10", "9" }) {
        expectFits(kHuge, hero, L::kMomentHeroW);
    }
    for (const char* sub : { S::kToFinish, S::kToTheBell }) {
        expectFits(kChoice, sub, L::kMomentSubW);
    }
    expectFits(kChoice, FMT(yardLabel(b, sizeof(b), kManyYards)), L::kMomentSubW);
    expectFits(kTitle, FMT(yardTitle(b, sizeof(b), kManyYards + 1)), L::kMomentSubW);
    expectFits(kTitle, FMT(duration(b, sizeof(b), kLongest)), L::kMomentSubW);

    std::vector<std::string> lines;
    for (bool imp : { false, true }) {
        lines.push_back(FMT(needLine(b, sizeof(b), kLongest, imp)));
        lines.push_back(FMT(needLine(b, sizeof(b), 0, imp)));
    }
    for (bool h12 : { false, true }) {
        lines.push_back(FMT(bellAt(b, sizeof(b), kNoon, h12)));
    }
    lines.push_back(FMT(restLine(b, sizeof(b), kLongest)));
    for (const std::string& l : lines) {
        expectFits(kBody, l, L::kMomentLineW);
    }
    // Race resumed and OUT: their lines sit in the wide middle of the screen.
    expectFits(kBody, FMT(resumedLine(b, sizeof(b), kManyYards, kLongest)), L::kMomentMidW);
    expectFits(kBody, printf1(S::kNotFinished, kManyYards), L::kMomentMidW);
    expectFitsTitle(S::kRaceResumed, L::kMomentSubW);
    expectFits(kChoice, FMT(undo(b, sizeof(b), 10)), L::kUndoPillW - 12);

    // OUT's choices, inside their rounded pills.
    expectFits(kChoice, S::kKeepGoing, L::kOutChoiceW - 20 - 24);
    expectFits(kCaption, S::kUnofficialSub, L::kOutChoiceW - 20 - 24);
    expectFits(kChoice, S::kEndRace, 130 - 16);
    // OUT on the last lap of a 48 hour race of 15 minute laps.
    expectFits(kBody, printf1(S::kNotFinished, 192), L::kMomentMidW);
    expectFits(kChoice, FMT(yardLabel(b, sizeof(b), 192)), L::kMomentSubW);
}

TEST(RaceStrings, FinishedMoment)
{
    // "FINISHED" in Title (the Huge face has no F, S or H), the laps in
    // Choice, the total time in Big: 48 hours of 15 minute laps at worst.
    expectFits(kTitle, S::kFinished, L::kMomentSubW);
    for (uint32_t laps : { 1u, 3u, 24u, 192u }) {
        expectFits(kChoice, FMT(lapCount(b, sizeof(b), laps)), L::kMomentSubW);
    }
    EXPECT_EQ(FMT(lapCount(b, sizeof(b), 1)), "1 lap");
    EXPECT_EQ(FMT(lapCount(b, sizeof(b), 24)), "24 laps");
    for (uint32_t sec : { 9u * 60u, 24u * 3600u, 24u * 3600u - 1u, 48u * 3600u, 48u * 3600u - 1u }) {
        expectFits(kBig, FMT(hours(b, sizeof(b), sec)), L::kMomentHeroW);
    }
    EXPECT_EQ(FMT(hours(b, sizeof(b), 48u * 3600u)), "48:00:00");
}

TEST(RaceStrings, RaceLengthText)
{
    EXPECT_EQ(FMT(raceLength(b, sizeof(b), 0)), "No limit");
    EXPECT_EQ(FMT(raceLength(b, sizeof(b), 24 * 60)), "24 h");
    EXPECT_EQ(FMT(raceLength(b, sizeof(b), 9)), "9 min");
    Race::Setup setup;
    setup.loopM   = 4000;
    setup.raceMin = 24 * 60;
    EXPECT_EQ(FMT(setupLine(b, sizeof(b), setup)), "60 min, 4 km, 24 h");
    setup.raceMin = 0;
    EXPECT_EQ(FMT(setupLine(b, sizeof(b), setup)), "60 min, 4.00 km") << "No limit: as before";

    // With a race length the lap distance has one decimal, none when whole.
    Race::Setup s;
    s.raceMin = 48 * 60;
    s.loopM   = 6706;
    EXPECT_EQ(FMT(setupLine(b, sizeof(b), s)), "60 min, 6.7 km, 48 h");
    s.imperial = true;
    s.yardMin  = 45;
    EXPECT_EQ(FMT(setupLine(b, sizeof(b), s)), "45 min, 4.2 mi, 48 h");
    s.loopM = 8000;   // 4.97 mi
    EXPECT_EQ(FMT(setupLine(b, sizeof(b), s)), "45 min, 5 mi, 48 h");
    s.loopM = 1609;
    EXPECT_EQ(FMT(setupLine(b, sizeof(b), s)), "45 min, 1 mi, 48 h");
    s.imperial = false;
    s.loopM    = 10000;
    EXPECT_EQ(FMT(setupLine(b, sizeof(b), s)), "45 min, 10 km, 48 h");
    s.loopM = 1609;
    EXPECT_EQ(FMT(setupLine(b, sizeof(b), s)), "45 min, 1.6 km, 48 h");
}

TEST(RaceStrings, RaceMenuAndHold)
{
    expectFits(kBody, S::kHoldR1, 120);
    for (const char* what : { S::kHoldToEnd, S::kHoldToDiscard, S::kHoldToStayIn }) {
        expectFitsTitle(what, L::kMomentSubW);
    }
    expectFits(kHuge, "3", L::kMomentHeroW);
}

TEST(RaceStrings, LapList)
{
    // AfterScreens.cpp: Run, Rest, Distance, Pace and HR at y 70, 96, 122,
    // 148 and 174, inside a circle of 104, at most 2 x kLapRowHalf wide.
    for (const char* tag : { S::kUnofficial, S::kRunningTag, S::kOut, S::kNotTimedTag }) {
        expectFits(kCaption, tag, 120 - 12);
    }
    auto box = [](int y) { return 2 * halfWidth(y, y + 24, 104, L::kLapRowHalf); };
    expectRow(S::kRunRow, FMT(duration(b, sizeof(b), kLongest)), box(70));
    expectRow(S::kRestRow, FMT(duration(b, sizeof(b), kLongest)), box(96));
    expectRow(S::kRestRow, S::kNoValue, box(96));
    for (bool imp : { false, true }) {
        // A GPS loop can read well over the real 6.7 km.
        expectRow(S::kDistRow, FMT(distanceUnit(b, sizeof(b), 12990, imp)), box(122));
        expectRow(S::kPaceRow, FMT(pace(b, sizeof(b), kLongest, imp)) + " " + F::perUnit(imp), box(148));
    }
    expectRow(S::kHrRow, FMT(heartRate(b, sizeof(b), 220)), box(174));

    // THIS LAP: the heart rate in Big in a grid cell's width, then Distance,
    // Pace and Time at y 112, 138 and 164.
    expectFits(kHeader, S::kHrLabel, L::kCellW);
    expectFits(kBig, FMT(heartRate(b, sizeof(b), 220)), L::kCellW);
    expectFits(kBig, FMT(heartRate(b, sizeof(b), 0)), L::kCellW);
    for (bool imp : { false, true }) {
        expectRow(S::kDistRow, FMT(distanceUnit(b, sizeof(b), 12990, imp)), box(112));
        expectRow(S::kPaceRow, FMT(pace(b, sizeof(b), kLongest, imp)) + " " + F::perUnit(imp), box(138));
    }
    expectRow(S::kDistRow, S::kNoValue, box(112));
    expectRow(S::kTimeRow, FMT(duration(b, sizeof(b), kLongest)), box(164));
}

TEST(RaceStrings, Summary)
{
    expectFits(kBig, std::to_string(kManyYards), 110);
    expectFits(kBig, std::to_string(192), 110);
    {
        Race::Summary s = longestSummary(true);
        s.yards = 192;   // OUT on lap 193 of an unlimited race; the pill must still fit
        expectFits(kChoice, FMT(status(b, sizeof(b), s)), L::kStatusPillMaxW - L::kPillPad);
    }
    expectFits(kBody, S::kLaps, 80);
    expectFits(kBody, S::kLap, 80);
    for (bool out : { false, true }) {
        const Race::Summary s = longestSummary(out);
        // The status pill is its text plus the rounded ends.
        expectFits(kChoice, FMT(status(b, sizeof(b), s)), L::kStatusPillMaxW - L::kPillPad);
        expectFits(kCaption, printf1(S::kPlusUnofficial, 99), 140);
        // Total time: Choice up to 99 hours, Caption past it.
        expectFits(kChoice, FMT(hours(b, sizeof(b), 99 * 3600 + kLongest)), L::kSumCellW);
        expectFits(kCaption, FMT(hours(b, sizeof(b), s.totalSec)), L::kSumCellW);
        for (bool imp : { false, true }) {
            expectFits(kChoice, FMT(distance(b, sizeof(b), s.totalM, imp)), L::kSumCellW);
        }
        expectFits(kCaption, FMT(duration(b, sizeof(b), s.bestSec)), L::kSumSmallW);
        expectFits(kCaption, FMT(duration(b, sizeof(b), s.avgSec)), L::kSumSmallW);
        expectFits(kCaption, FMT(heartRate(b, sizeof(b), s.avgHr)), L::kSumSmallW);
    }
    for (const char* label : { S::kTotal, S::kKmLabel, S::kMiLabel }) {
        expectFits(kHeader, label, L::kSumCellW);
    }
    for (const char* label : { S::kBest, S::kAverage, S::kHrLabel, S::kAvgHr }) {
        expectFits(kHeader, label, L::kSumSmallW);
    }
}

TEST(RaceStrings, ColourSheet)
{
    // Choice when it fits 80, else Caption: Caption must fit.
    for (const char* name : { S::kRun, S::kRest, S::kWarnSwatch, S::kOut, S::kDone, S::kSelSwatch }) {
        expectFits(kCaption, name, 80);
    }
}

TEST(RaceStrings, UnitsAndPlaceholders)
{
    // Short words used inside other strings: they must exist in the faces they join.
    for (const char* w : { S::kKm, S::kMi, S::kPerKm, S::kPerMi, S::kNoValue, S::kRun, S::kRest,
                           S::kRestLabel }) {
        expectFits(kChoice, w, L::kLensW);
        expectFits(kBody, w, L::kLensW);
    }
}

} // namespace
