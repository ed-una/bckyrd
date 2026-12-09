/**
 ******************************************************************************
 * @file    RaceScreen.cpp
 * @brief   RUN and REST, the race face (see RaceScreens.hpp).
 *
 * The lap ring, the phase pill at the top and the hero number below it: the
 * time left to finish the lap in RUN, the time to the next bell in REST.
 * Below the hero a grid with teal dividers (RunLVGL's data screens):
 *  - RUN: NEED | PACE, then the whole race's distance across the bottom;
 *  - REST: LAPS | LAST, then HR | BELL (or the undo pill while it lasts).
 * Everything sits inside the ring (radius 101), so each row is only as wide
 * as the circle allows at its height.
 ******************************************************************************
 */

#include "gui/screens/RaceScreens.hpp"

#include <cstdio>

#include "SDK/GUI/Button.hpp"

#include "gui/race/RaceFormat.hpp"
#include "gui/race/RaceLayout.hpp"
#include "gui/race/RaceStrings.hpp"
#include "gui/screens/ScreenManager.hpp"

namespace S = RaceStrings;
namespace L = RaceLayout;
namespace P = Theme::Palette;
using Theme::Type;
using Btn = Widgets::Buttons;
namespace Key = SDK::GUI::Button;

namespace
{

constexpr int32_t kPillY     = 34;
constexpr int32_t kPillH     = 26;
constexpr int32_t kHeroBase  = 108;   ///< the hero's baseline

// Below the hero: a teal rule, then two rows. Row 1 is two big values,
// row 2 two smaller ones (REST) or the race total (RUN).
constexpr int32_t kRuleY     = 114;
constexpr int32_t kRow1Label = 117;   ///< row 1's labels
constexpr int32_t kRow1Base  = 155;   ///< row 1's values (Action)
constexpr int32_t kRule2Y    = 161;
constexpr int32_t kRow2Label = 163;   ///< row 2's labels
constexpr int32_t kRow2Base  = 198;   ///< row 2's values

/// After Keep going on OUT, R1 on RUN does nothing for this long, so a
/// second press does not finish the unofficial lap at once.
constexpr uint32_t kKeepGoingGuardMs = 5000;

/// True while R1 is held off after Keep going.
bool keepGoingGuarded(Model& m)
{
    Model::UiState& ui = m.ui();
    if (ui.keepGoingGuard && lv_tick_elaps(ui.keepGoingAt) >= kKeepGoingGuardMs) {
        ui.keepGoingGuard = false;
    }
    return ui.keepGoingGuard;
}

void hero(lv_obj_t* parent, uint32_t sec)
{
    char t[16];
    RaceFormat::duration(t, sizeof(t), sec);
    RaceUi::textOnBaseline(parent, Type::Huge, t, 120 - L::kHeroW / 2, kHeroBase, L::kHeroW);
}

} // namespace

void RaceScreen::grid(const char* l1, const char* v1, const char* l2, const char* v2, bool fullDivider)
{
    Theme::hline(mRoot, 34, kRuleY, 172);
    const int32_t end = fullDivider ? kRow2Base : kRule2Y - 2;
    Theme::vline(mRoot, 119, kRuleY + 4, end - kRuleY - 6);
    RaceUi::cell(mRoot, 74, L::kCellW, kRow1Label, l1, Type::Action, kRow1Base, v1);
    RaceUi::cell(mRoot, 166, L::kCellW, kRow1Label, l2, Type::Action, kRow1Base, v2);
    Theme::hline(mRoot, 44, kRule2Y, 152);
}

void RaceScreen::gridRow2(const char* l1, const char* v1, const char* l2, const char* v2)
{
    RaceUi::cell(mRoot, 86, L::kSmallCellW, kRow2Label, l1, Type::Choice, kRow2Base, v1);
    RaceUi::cell(mRoot, 154, L::kSmallCellW, kRow2Label, l2, Type::Choice, kRow2Base, v2);
}

void RaceScreen::lapPill(const Race::View& v, int32_t y)
{
    char t[24];
    uint32_t fill = RaceUi::phaseColour(v.live.phase);
    const char* text = t;
    if (v.live.phase == Race::Phase::Rest) {
        text = S::kRest;
    } else if (v.live.unofficial) {
        fill = P::kOutRed;
        text = S::kUnofficial;
    } else {
        RaceFormat::yardLabel(t, sizeof(t), v.live.yard);
    }
    const lv_font_t* f = Theme::fitFont(text, L::kYardPillW - 12,
                                        { Theme::font(Type::Choice), Theme::font(Type::Caption) });
    mPill = std::make_unique<RaceUi::Pill>(mRoot, 120 - L::kYardPillW / 2, y, L::kYardPillW, kPillH,
                                           fill, text, f == Theme::font(Type::Choice) ? Type::Choice
                                                                                      : Type::Caption);
}

void RaceScreen::build()
{
    const Race::View& v = mModel.race();
    mRing = std::make_unique<RaceUi::YardRing>(mRoot);
    mRing->set(v.live.phase, v.live.yardSec, v.live.runSec, v.live.secLeft);

    const bool rest = v.live.phase == Race::Phase::Rest;
    lapPill(v, kPillY);
    hero(mRoot, v.live.secLeft);

    if (rest) {
        buildRest(v);
    } else {
        buildRun(v);
    }

    if (rest && v.live.undoSec > 0) {
        char t[16];
        RaceFormat::undo(t, sizeof(t), v.live.undoSec);
        mUndo = std::make_unique<RaceUi::Pill>(mRoot, 120 - L::kUndoPillW / 2, kRule2Y + 8, L::kUndoPillW, 28,
                                               P::kText, t, Type::Choice);
    }

    // The battery, under the bottom row (once the service has sent it).
    if (v.battery > 0) {
        char b[8];
        std::snprintf(b, sizeof(b), S::kBatteryPct, unsigned(v.battery));
        RaceUi::text(mRoot, Type::Header, b, 120 - L::kBatteryW / 2, L::kBatteryY, L::kBatteryW);
    }

    // L1: THIS LAP (RUN) or the lap just finished (REST), then older laps.
    // R1: finish the lap (RUN; not just after Keep going) or undo (REST, while
    // it can). R2: the race menu.
    const Btn::Color r1 = rest ? (v.live.undoSec > 0 ? Btn::AMBER : Btn::NONE)
                               : (keepGoingGuarded(mModel) ? Btn::NONE : Btn::GREEN);
    mButtons = std::make_unique<Btn>(mRoot);
    mButtons->set(Btn::WHITE, Btn::NONE, r1, Btn::WHITE);
}

void RaceScreen::onKey(uint8_t code)
{
    const Race::Live& l = mModel.race().live;
    switch (code) {
        case Key::R1:
            if (l.phase == Race::Phase::Run) {
                if (keepGoingGuarded(mModel)) {
                    break;   // the press that chose Keep going, or one straight after it
                }
                mModel.closeLap();
            } else if (l.phase == Race::Phase::Rest && l.undoSec > 0) {
                mModel.undo();
            }
            break;
        case Key::L1:
            mModel.openLaps(Model::LapsFrom::Race);
            break;
        case Key::R2:
            mModel.ui().menuSel = 0;
            ScreenManager::instance().goTo(ScreenId::RaceMenu);
            break;
        default:
            break;
    }
}

void RaceScreen::onRaceUpdate()
{
    ScreenManager::instance().refresh();
}

// -----------------------------------------------------------------------------
// RUN

void RaceScreen::buildRun(const Race::View& v)
{
    const bool imp = v.setup.imperial;
    const bool fix = v.live.gps == Race::Gps::Fix;
    char need[16], pace[16], total[24];
    RaceFormat::pace(need, sizeof(need), fix ? v.live.needSkm : 0, imp);
    RaceFormat::pace(pace, sizeof(pace), fix ? v.live.paceSkm : 0, imp);

    grid(S::kNeedLabel, need, S::kPaceLabel, pace, false);

    // The whole race's distance, across the bottom. Without a fix the label
    // says why the distance stands still.
    const char* label = S::kTotal;
    if (v.live.gps == Race::Gps::Off) {
        label = S::kNoGpsLabel;
    } else if (!fix) {
        label = S::kFindingLabel;
    }
    RaceUi::text(mRoot, Type::Header, label, 120 - L::kTotalW / 2, kRow2Label, L::kTotalW);
    if (v.live.gps == Race::Gps::Off && v.live.raceM == 0) {
        RaceUi::textOnBaseline(mRoot, Type::Action, S::kNoValue, 120 - L::kTotalW / 2, kRow2Base, L::kTotalW);
        return;
    }

    // The number in Action (Choice past 999.99), the unit in Body after it,
    // on one baseline, the pair centred: "248.12 km" whole in Action would
    // run into the ring at this height.
    RaceFormat::distance(total, sizeof(total), v.live.raceM, imp);
    const char* unit = RaceFormat::unit(imp);
    const lv_font_t* bodyF = Theme::font(Type::Body);
    lv_point_t us;
    lv_text_get_size(&us, unit, bodyF, 0, 0, LV_COORD_MAX, LV_TEXT_FLAG_NONE);
    const int32_t numberW = L::kTotalW - L::kTotalGap - us.x;
    const lv_font_t* f = Theme::fitFont(total, numberW,
                                        { Theme::font(Type::Action), Theme::font(Type::Choice) });
    const Type face = f == Theme::font(Type::Action) ? Type::Action : Type::Choice;
    lv_point_t ns;
    lv_text_get_size(&ns, total, Theme::font(face), 0, 0, LV_COORD_MAX, LV_TEXT_FLAG_NONE);
    const int32_t x0 = 120 - (ns.x + L::kTotalGap + us.x) / 2;
    RaceUi::textOnBaseline(mRoot, face, total, x0, kRow2Base, ns.x + 2, LV_TEXT_ALIGN_LEFT);
    RaceUi::textOnBaseline(mRoot, Type::Body, unit, x0 + ns.x + L::kTotalGap, kRow2Base, us.x + 2,
                           LV_TEXT_ALIGN_LEFT);
}

// -----------------------------------------------------------------------------
// REST

void RaceScreen::buildRest(const Race::View& v)
{
    char laps[16], last[16], hr[16], bell[16];
    std::snprintf(laps, sizeof(laps), "%u", unsigned(v.live.yardsDone));
    RaceFormat::duration(last, sizeof(last), v.live.runSec);
    RaceFormat::heartRate(hr, sizeof(hr), v.live.hr);
    RaceFormat::timeOfDay(bell, sizeof(bell), v.live.bellMin, v.live.h12);

    grid(S::kLapsLabel, laps, S::kLastLabel, last, v.live.undoSec == 0);
    if (v.live.undoSec == 0) {
        gridRow2(S::kHrLabel, hr, S::kBellLabel, bell);
    }
}
