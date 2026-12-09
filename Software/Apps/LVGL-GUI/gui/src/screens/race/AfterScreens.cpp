/**
 ******************************************************************************
 * @file    AfterScreens.cpp
 * @brief   The lap list page and THIS LAP, the summary (and Last race) and the design
 *          gallery's colour sheet (see RaceScreens.hpp).
 ******************************************************************************
 */

#include "gui/screens/RaceScreens.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>

#include "SDK/GUI/Button.hpp"

#include "gui/race/RaceFormat.hpp"
#include "gui/race/RaceLayout.hpp"
#include "gui/race/RaceStrings.hpp"
#include "gui/widgets/Ui.hpp"
#include "gui/screens/ScreenManager.hpp"

namespace S = RaceStrings;
namespace L = RaceLayout;
namespace P = Theme::Palette;
using Theme::Type;
using Btn = Widgets::Buttons;
namespace Key = SDK::GUI::Button;

namespace
{
constexpr int32_t kInside = 104;   ///< text inside the button hint arcs

int32_t halfWidth(int32_t y0, int32_t y1, int32_t cap)
{
    const int32_t dy = std::max(std::abs(y0 - 120), std::abs(y1 - 120));
    if (dy >= kInside) {
        return 0;
    }
    const int32_t h = static_cast<int32_t>(std::sqrt(static_cast<double>(kInside * kInside - dy * dy)));
    return std::min(h, cap);
}

/// A lap page row: the name in Body on the left, the value in Choice on the right.
void row(lv_obj_t* parent, int32_t y, const char* label, const char* value)
{
    const int32_t half = halfWidth(y, y + 24, L::kLapRowHalf);
    RaceUi::text(parent, Type::Body, label, 120 - half, y, half * 2, LV_TEXT_ALIGN_LEFT);
    RaceUi::text(parent, Type::Choice, value, 120 - half, y - 1, half * 2, LV_TEXT_ALIGN_RIGHT);
}

/// "7:28 /km": a lap's average pace.
void lapPace(char* out, size_t n, uint32_t runSec, uint32_t distM, bool imp)
{
    char p[16];
    const uint32_t secPerKm = distM > 0 ? static_cast<uint32_t>(static_cast<uint64_t>(runSec) * 1000u / distM) : 0;
    RaceFormat::pace(p, sizeof(p), secPerKm, imp);
    std::snprintf(out, n, "%s %s", p, RaceFormat::perUnit(imp));
}

// THIS LAP: heart rate big, then the lap's distance, average pace and time.
constexpr int32_t kThisHrLabel = 44;    ///< "HR", Header
constexpr int32_t kThisHrBase  = 98;    ///< the heart rate, Big
constexpr int32_t kThisRow1    = 112;   ///< Distance, Pace, Time rows
constexpr int32_t kThisPitch   = 26;
} // namespace

// -----------------------------------------------------------------------------

void LapScreen::build()
{
    const Race::View& v = mModel.race();
    if (v.thisLap) {
        buildThisLap(v);
    } else {
        buildPage(v);
    }

    // L1: an older lap. L2: a newer one, and past the newest back where the
    // list was opened. R2: back.
    mButtons = std::make_unique<Btn>(mRoot);
    mButtons->set(v.lapIndex > 0 ? Btn::WHITE : Btn::NONE, Btn::WHITE, Btn::NONE, Btn::WHITE);
}

void LapScreen::buildThisLap(const Race::View& v)
{
    const Race::Live& l = v.live;
    const bool imp = v.setup.imperial;
    char t[32];

    Ui::Header header(mRoot, S::kThisLap);

    RaceFormat::heartRate(t, sizeof(t), l.hr);
    RaceUi::cell(mRoot, 120, L::kCellW, kThisHrLabel, S::kHrLabel, Type::Big, kThisHrBase, t);

    if (l.gps == Race::Gps::Off) {
        std::snprintf(t, sizeof(t), "%s", S::kNoValue);
    } else {
        RaceFormat::distanceUnit(t, sizeof(t), l.distM, imp);
    }
    row(mRoot, kThisRow1, S::kDistRow, t);
    lapPace(t, sizeof(t), l.runSec, l.gps == Race::Gps::Off ? 0 : l.distM, imp);
    row(mRoot, kThisRow1 + kThisPitch, S::kPaceRow, t);
    RaceFormat::duration(t, sizeof(t), l.runSec);
    row(mRoot, kThisRow1 + 2 * kThisPitch, S::kTimeRow, t);
}

void LapScreen::buildPage(const Race::View& v)
{
    const Race::Yard& y = v.lap;
    const bool imp = v.setup.imperial;
    char t[32];

    RaceFormat::lapHeader(t, sizeof(t), y.number, v.lapCount);
    Ui::Header header(mRoot, t);

    if (!y.official) {
        mTag = std::make_unique<RaceUi::Pill>(mRoot, 60, 40, 120, 24, P::kOutRed, S::kUnofficial,
                                              Type::Caption);
    } else if (!y.timed) {
        // Counted by "I'm still in" with no finish press: when it was
        // finished is not known, so no run, rest or pace.
        mTag = std::make_unique<RaceUi::Pill>(mRoot, 60, 40, 120, 24, P::kWarnAmber, S::kNotTimedTag,
                                              Type::Caption);
    } else if (!y.closed && y.running) {
        mTag = std::make_unique<RaceUi::Pill>(mRoot, 60, 40, 120, 24, P::kRunLime, S::kRunningTag,
                                              Type::Caption);
    } else if (!y.closed) {
        // The lap the bell caught: not finished, and the race went OUT on it.
        mTag = std::make_unique<RaceUi::Pill>(mRoot, 60, 40, 120, 24, P::kOutRed, S::kOut,
                                              Type::Caption);
    }

    if (y.timed) {
        RaceFormat::duration(t, sizeof(t), y.runSec);
    } else {
        std::snprintf(t, sizeof(t), "%s", S::kNoValue);
    }
    row(mRoot, 70, S::kRunRow, t);
    if (y.closed && y.timed) {
        RaceFormat::duration(t, sizeof(t), y.restSec);
    } else {
        std::snprintf(t, sizeof(t), "%s", S::kNoValue);
    }
    row(mRoot, 96, S::kRestRow, t);
    RaceFormat::distanceUnit(t, sizeof(t), y.distM, imp);
    row(mRoot, 122, S::kDistRow, t);
    if (y.timed) {
        lapPace(t, sizeof(t), y.runSec, y.distM, imp);
    } else {
        std::snprintf(t, sizeof(t), "%s", S::kNoValue);
    }
    row(mRoot, 148, S::kPaceRow, t);
    RaceFormat::heartRate(t, sizeof(t), y.avgHr);
    row(mRoot, 174, S::kHrRow, t);
}

void LapScreen::onKey(uint8_t code)
{
    switch (code) {
        case Key::L1: mModel.lapOlder(); break;
        case Key::L2: mModel.lapNewer(); break;
        case Key::R2: mModel.leaveLaps(); break;
        default: break;
    }
}

void LapScreen::onRaceUpdate()
{
    // THIS LAP is built from the race as it runs; the other pages come as
    // LAP_PAGE messages (onLapPage).
    if (mModel.race().thisLap) {
        ScreenManager::instance().refresh();
    }
}

void LapScreen::onLapPage()
{
    ScreenManager::instance().refresh();
}

void LapScreen::onIdleTimeout()
{
    if (mModel.ui().lapsFrom == Model::LapsFrom::Race) {
        mModel.leaveLaps();
    }
}

// -----------------------------------------------------------------------------

void SummaryScreen::build()
{
    const Race::View& v = mModel.race();
    const Race::Summary& s = mLastRace ? v.lastRace : v.summary;
    const bool imp = v.setup.imperial;
    char t[32];

    if (mLastRace) {
        char d[16];
        RaceFormat::date(d, sizeof(d), s.day, s.month);
        std::snprintf(t, sizeof(t), "%s, %s", S::kLastRaceHeader, d);
        Ui::Header header(mRoot, t);
    } else {
        Ui::Header header(mRoot, S::kSummaryHeader);
    }

    // "37 laps": the number in Big, the word in Body, on one baseline.
    std::snprintf(t, sizeof(t), "%u", unsigned(s.yards));
    RaceUi::textOnBaseline(mRoot, Type::Big, t, 20, 76, 110, LV_TEXT_ALIGN_RIGHT);
    RaceUi::textOnBaseline(mRoot, Type::Body, s.yards == 1 ? S::kLap : S::kLaps, 136, 76, 80,
                           LV_TEXT_ALIGN_LEFT);

    // The status pill is as wide as its text.
    RaceFormat::status(t, sizeof(t), s);
    lv_point_t sz;
    lv_text_get_size(&sz, t, Theme::font(Type::Choice), 0, 0, LV_COORD_MAX, LV_TEXT_FLAG_NONE);
    const int32_t pillW = std::min<int32_t>(sz.x + L::kPillPad, L::kStatusPillMaxW);
    mStatus = std::make_unique<RaceUi::Pill>(mRoot, 120 - pillW / 2, 82, pillW, 26,
                                             s.out ? P::kOutRed : P::kDoneTeal, t, Type::Choice);
    if (s.extra > 0) {
        std::snprintf(t, sizeof(t), S::kPlusUnofficial, unsigned(s.extra));
        RaceUi::text(mRoot, Type::Caption, t, 50, 106, 140);
    }

    // Total time and distance, then best lap, average lap and heart rate.
    // No dividers between the cells: the space between them is the divider.
    Theme::hline(mRoot, 30, 128, 180);
    // Past 99 hours ("125:00:00") the total drops to Caption.
    RaceFormat::hours(t, sizeof(t), s.totalSec);
    lv_text_get_size(&sz, t, Theme::font(Type::Choice), 0, 0, LV_COORD_MAX, LV_TEXT_FLAG_NONE);
    RaceUi::cell(mRoot, 72, L::kSumCellW, 131, S::kTotal,
                 sz.x <= L::kSumCellW ? Type::Choice : Type::Caption, 166, t);
    RaceFormat::distance(t, sizeof(t), s.totalM, imp);
    RaceUi::cell(mRoot, 168, L::kSumCellW, 131, imp ? S::kMiLabel : S::kKmLabel, Type::Choice, 166, t);

    Theme::hline(mRoot, 40, 172, 160);
    RaceFormat::duration(t, sizeof(t), s.bestSec);
    RaceUi::cell(mRoot, 66, L::kSumSmallW, 175, S::kBest, Type::Caption, 205, t);
    RaceFormat::duration(t, sizeof(t), s.avgSec);
    RaceUi::cell(mRoot, 120, L::kSumSmallW, 175, S::kAverage, Type::Caption, 205, t);
    RaceFormat::heartRate(t, sizeof(t), s.avgHr);
    RaceUi::cell(mRoot, 174, L::kSumSmallW, 175, S::kHrLabel, Type::Caption, 205, t);

    // L1/L2: the lap list. R2: done.
    const Btn::Color laps = v.lastLaps > 0 ? Btn::WHITE : Btn::NONE;
    mButtons = std::make_unique<Btn>(mRoot);
    mButtons->set(laps, laps, Btn::NONE, Btn::WHITE);
}

void SummaryScreen::onKey(uint8_t code)
{
    switch (code) {
        case Key::L1:
        case Key::L2:
            mModel.openLaps(mLastRace ? Model::LapsFrom::LastRace : Model::LapsFrom::Summary);
            break;
        case Key::R2:
            mModel.ui().homeSel = 0;
            ScreenManager::instance().goTo(ScreenId::Home);
            break;
        default:
            break;
    }
}

void SummaryScreen::onRaceUpdate()
{
    // The summary message can follow the screen.
    ScreenManager::instance().refresh();
}

// -----------------------------------------------------------------------------

void ColourSheetScreen::build()
{
    Ui::Header header(mRoot, S::kColoursHeader);

    struct Swatch { const char* name; uint32_t fill; uint32_t ink; };
    const Swatch sw[6] = {
        { S::kRun,        P::kRunLime,   P::kOnColour },
        { S::kRest,       P::kRestBlue,  P::kOnColour },
        { S::kWarnSwatch, P::kWarnAmber, P::kOnColour },
        { S::kOut,        P::kOutRed,    P::kOnColour },
        { S::kDone,       P::kDoneTeal,  P::kOnColour },
        { S::kSelSwatch,  P::kLens,      P::kText },
    };
    for (uint8_t i = 0; i < 6; ++i) {
        const int32_t x = (i % 2) == 0 ? 30 : 122;
        const int32_t y = 44 + (i / 2) * 42;
        lv_point_t sz;
        lv_text_get_size(&sz, sw[i].name, Theme::font(Type::Choice), 0, 0, LV_COORD_MAX,
                         LV_TEXT_FLAG_NONE);
        const Type face = sz.x <= 80 ? Type::Choice : Type::Caption;
        mSwatches[i] = std::make_unique<RaceUi::Pill>(mRoot, x, y, 88, 34, sw[i].fill, sw[i].name, face,
                                                      sw[i].ink);
    }

    // The shapes: the ring's grey track and the teal divider.
    Theme::box(mRoot, 60, 176, 120, 6, P::kMuted, 3);
    Theme::hline(mRoot, 60, 188, 120, P::kDoneTeal);
}
