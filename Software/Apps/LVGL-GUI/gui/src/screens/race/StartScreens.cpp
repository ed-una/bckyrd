/**
 ******************************************************************************
 * @file    StartScreens.cpp
 * @brief   Before the race: Home, Settings, New race, the start time
 *          picker and the wait for a timed start (see RaceScreens.hpp).
 ******************************************************************************
 */

#include "gui/screens/RaceScreens.hpp"

#include <cstdio>

#include "SDK/GUI/Button.hpp"

#include "gui/Assets.hpp"
#include "gui/race/RaceFormat.hpp"
#include "gui/race/RaceLayout.hpp"
#include "gui/race/RaceStrings.hpp"
#include "gui/widgets/Ui.hpp"
#include "gui/screens/ScreenManager.hpp"
#include "RaceSettings.hpp"

namespace S = RaceStrings;
namespace L = RaceLayout;
namespace P = Theme::Palette;
using Theme::Type;
using Btn  = Widgets::Buttons;
using Item = SDK::LVGL::WheelMenu::Item;
namespace Key = SDK::GUI::Button;

namespace
{
/// A wheel item with its hint line shown only when selected.
Item tipItem(const char* text, const char* tip)
{
    Item it;
    it.style   = Item::Style::Tip;
    it.text    = text;
    it.tip     = tip;
    it.itemTip = "";
    it.centerFont = Theme::fitTitle(text, L::kLensW);
    return it;
}

Item simpleItem(const char* text)
{
    Item it;
    it.text = text;
    it.centerFont = Theme::fitTitle(text, L::kLensW);
    return it;
}
ScreenManager& screens()
{
    return ScreenManager::instance();
}
} // namespace

// -----------------------------------------------------------------------------

void ScreenTimer::start(uint32_t ms, void (*cb)(void* user), void* user)
{
#ifdef BCKYRD_DESIGN_GALLERY
    (void)ms; (void)cb; (void)user;
#else
    stop();
    mCb    = cb;
    mUser  = user;
    mTimer = lv_timer_create(&ScreenTimer::timerCb, ms, this);
    if (mTimer) {
        lv_timer_set_repeat_count(mTimer, 1);
        lv_timer_set_auto_delete(mTimer, false);
    }
#endif
}

void ScreenTimer::stop()
{
    if (mTimer) {
        lv_timer_delete(mTimer);
        mTimer = nullptr;
    }
}

void ScreenTimer::timerCb(lv_timer_t* t)
{
    auto* self = static_cast<ScreenTimer*>(lv_timer_get_user_data(t));
    if (self->mCb) {
        self->mCb(self->mUser);
    }
}

// -----------------------------------------------------------------------------

void HomeScreen::build()
{
    const Race::View& v = mModel.race();
    Ui::Header header(mRoot, S::kAppName);

    RaceFormat::setupLine(mSetup, sizeof(mSetup), v.setup);
    RaceUi::text(mRoot, Type::Caption, mSetup, 120 - L::kSetupLineW / 2, 41, L::kSetupLineW);
    if (v.hasLastRace) {
        RaceFormat::lastRaceLine(mLast, sizeof(mLast), v.lastRace);
    } else {
        std::snprintf(mLast, sizeof(mLast), "%s", S::kNoRaces);
    }
    RaceUi::text(mRoot, Type::Caption, mLast, 120 - L::kLineW / 2, 62, L::kLineW);

    mItems[0] = simpleItem(S::kStartRace);
    mItems[1] = simpleItem(S::kLastRace);
    mItems[2] = simpleItem(S::kSettings);
    mWheel = std::make_unique<RaceUi::Wheel>(mRoot, mItems, 3);
    mWheel->select(mSelected);

    mButtons = std::make_unique<Btn>(mRoot);
    mButtons->set(Btn::NONE, Btn::NONE, Btn::AMBER, Btn::WHITE);
}

void HomeScreen::onHide()
{
    mModel.ui().homeSel = static_cast<uint8_t>(mWheel->selected());
}

void HomeScreen::onKey(uint8_t code)
{
    switch (code) {
        case Key::L1: mWheel->prev(); break;
        case Key::L2: mWheel->next(); break;
        case Key::R1:
            switch (mWheel->selected()) {
                case 0:
                    mModel.ui().newRaceSel = 0;
                    screens().goTo(ScreenId::NewRace);
                    break;
                case 1:
                    if (mModel.race().hasLastRace) {
                        screens().goTo(ScreenId::LastRace);
                    }
                    break;
                default:
                    mModel.ui().settingsSel = 0;
                    screens().goTo(ScreenId::Settings);
                    break;
            }
            break;
        case Key::R2: mModel.exitApp(); break;
        default: break;
    }
}

void HomeScreen::onRaceUpdate()
{
    // The last race comes with the summary message, which can follow the screen.
    screens().refresh();
}

// -----------------------------------------------------------------------------

void SettingsScreen::fillValues()
{
    const Race::Setup& s = mModel.race().setup;
#ifdef BCKYRD_TEST_YARDS
    const bool testLap = s.yardMin == 3;
#else
    const bool testLap = false;
#endif
    if (testLap) {
        std::snprintf(mValues[StartEvery], sizeof(mValues[0]), "%s", S::kTestLap);
    } else {
        RaceFormat::yardTime(mValues[StartEvery], sizeof(mValues[0]), s.yardMin);
    }
#ifdef BCKYRD_TEST_YARDS
    const bool testRace = s.raceMin == 9;
#else
    const bool testRace = false;
#endif
    if (testRace) {
        std::snprintf(mValues[RaceLength], sizeof(mValues[0]), "%s", S::kTestRace);
    } else {
        RaceFormat::raceLength(mValues[RaceLength], sizeof(mValues[0]), s.raceMin);
    }
    RaceFormat::distanceUnit(mValues[LapDistance], sizeof(mValues[0]), s.loopM, s.imperial);
    const char* fixed[kCount] = {
        nullptr, nullptr, nullptr,
        s.lapClose == Race::LapClose::AtDistance ? S::kAtDistance : S::kButtonOnly,
        s.gps ? S::kOn : S::kOff,
        s.gpsInRests ? S::kOn : S::kOff,
        s.vibration ? S::kOn : S::kOff,
        s.sound ? S::kOn : S::kOff,
        s.warnings ? S::kOn : S::kOff,
        s.imperial ? S::kUnitsMi : S::kUnitsKm,
        S::kPaceAndHr,
    };
    for (uint8_t i = LapClose; i < kCount; ++i) {
        std::snprintf(mValues[i], sizeof(mValues[i]), "%s", fixed[i]);
    }
}

void SettingsScreen::onHide()
{
    mModel.ui().settingsSel = static_cast<uint8_t>(mWheel->selected());
}

void SettingsScreen::onKey(uint8_t code)
{
    switch (code) {
        case Key::L1: mWheel->prev(); return;
        case Key::L2: mWheel->next(); return;
        case Key::R2: screens().goTo(ScreenId::Home); return;
        case Key::R1: break;
        default: return;
    }

    Race::Setup s = mModel.race().setup;
    switch (mWheel->selected()) {
        case StartEvery:  s.yardMin = RaceSettings::nextYardMin(s.yardMin); break;
        case RaceLength:  s.raceMin = RaceSettings::nextRaceMin(s.raceMin); break;
        case LapDistance: s.loopM = RaceSettings::nextLoopM(s.loopM); break;
        case LapClose:
            s.lapClose = s.lapClose == Race::LapClose::Button ? Race::LapClose::AtDistance
                                                              : Race::LapClose::Button;
            break;
        case Gps:       s.gps = !s.gps; break;
        case GpsRests:  s.gpsInRests = !s.gpsInRests; break;
        case Vibration: s.vibration = !s.vibration; break;
        case Sound:     s.sound = !s.sound; break;
        case Warnings:  s.warnings = !s.warnings; break;
        case Units:
            s.imperial = !s.imperial;
            s.unitsSet = true;   // the runner chose: the watch's own setting no longer decides
            break;
        case RunAlerts:
        default:
            mModel.menu().settings.runAlerts.reset();
            screens().goTo(ScreenId::MenuRunAlerts);
            return;
    }
    mModel.saveRace(s);
    fillValues();
    mWheel->refresh();
}

void SettingsScreen::build()
{
    Ui::Header header(mRoot, S::kSettingsHeader);
    fillValues();

    const char* names[kCount] = { S::kStartEvery, S::kRaceLength, S::kLapDistance, S::kLapClose, S::kGps,
                                  S::kGpsInRests, S::kVibration, S::kSound, S::kWarnings, S::kUnits, S::kRunAlerts };
    for (uint8_t i = 0; i < kCount; ++i) {
        mItems[i] = tipItem(names[i], mValues[i]);
    }
    mWheel = std::make_unique<RaceUi::Wheel>(mRoot, mItems, kCount);
    mWheel->select(mSelected);

    // R1 changes the value in place (Run alerts opens its menu); R2 back.
    mButtons = std::make_unique<Btn>(mRoot);
    mButtons->set(Btn::NONE, Btn::NONE, Btn::AMBER, Btn::WHITE);

    RaceUi::text(mRoot, Type::Caption, S::kR1Changes, 120 - L::kLineW / 2, 50, L::kLineW);
}

// -----------------------------------------------------------------------------

void NewRaceScreen::build()
{
    const Race::View& v = mModel.race();
    Ui::Header header(mRoot, S::kNewRaceHeader);

    char setup[40];
    RaceFormat::setupLine(setup, sizeof(setup), v.setup);
    RaceUi::text(mRoot, Type::Caption, setup, 120 - L::kSetupLineW / 2, 50, L::kSetupLineW);

    RaceFormat::bellAt(mNextHour, sizeof(mNextHour), v.nextStartMin, v.live.h12);
    mItems[0] = tipItem(S::kStartNow, S::kAtTheBell);
    mItems[1] = tipItem(S::kNextHour, mNextHour);
    mItems[2] = tipItem(S::kSetTime, S::kPickATime);
    mWheel = std::make_unique<RaceUi::Wheel>(mRoot, mItems, 3);
    mWheel->select(mSelected);

    mButtons = std::make_unique<Btn>(mRoot);
    mButtons->set(Btn::NONE, Btn::NONE, Btn::AMBER, Btn::WHITE);
}

void NewRaceScreen::onHide()
{
    mModel.ui().newRaceSel = static_cast<uint8_t>(mWheel->selected());
}

void NewRaceScreen::onKey(uint8_t code)
{
    Race::View& v = mModel.race();
    switch (code) {
        case Key::L1: mWheel->prev(); break;
        case Key::L2: mWheel->next(); break;
        case Key::R1:
            switch (mWheel->selected()) {
                case 0:  mModel.startRace(true); break;
                case 1:  mModel.startRace(false, v.nextStartMin); break;
                default:
                    v.pickStartMin = v.nextStartMin;
                    screens().goTo(ScreenId::StartTime);
                    break;
            }
            break;
        case Key::R2: screens().goTo(ScreenId::Home); break;
        default: break;
    }
}

// -----------------------------------------------------------------------------

void StartTimeScreen::onKey(uint8_t code)
{
    constexpr uint16_t kDay = 24 * 60;
    Race::View& v = mModel.race();
    switch (code) {
        case Key::L1:
            v.pickStartMin = static_cast<uint16_t>((v.pickStartMin + 5) % kDay);
            screens().refresh();
            break;
        case Key::L2:
            v.pickStartMin = static_cast<uint16_t>((v.pickStartMin + kDay - 5) % kDay);
            screens().refresh();
            break;
        case Key::R1: mModel.startRace(false, v.pickStartMin); break;
        case Key::R2: screens().goTo(ScreenId::NewRace); break;
        default: break;
    }
}

void StartTimeScreen::build()
{
    const Race::View& v = mModel.race();
    Ui::Header header(mRoot, S::kStartAtHeader);

    // Later above, earlier below, as the buttons move it: L1 up, L2 down.
    char t[16];
    RaceFormat::timeOfDay(t, sizeof(t), static_cast<uint16_t>(v.pickStartMin + 5), v.live.h12);
    RaceUi::text(mRoot, Type::Body, t, 60, 52, 120);
    // The time in Huge; on a 12-hour watch "AM" or "PM" after it in Choice,
    // the pair centred together.
    RaceFormat::clockDigits(t, sizeof(t), v.pickStartMin, v.live.h12);
    const char* suffix = RaceFormat::meridiem(v.pickStartMin, v.live.h12);
    lv_point_t hs, ss {0, 0};
    lv_text_get_size(&hs, t, Theme::font(Type::Huge), 0, 0, LV_COORD_MAX, LV_TEXT_FLAG_NONE);
    const bool hasSuffix = *suffix != 0;
    if (hasSuffix) {
        lv_text_get_size(&ss, suffix, Theme::font(Type::Choice), 0, 0, LV_COORD_MAX, LV_TEXT_FLAG_NONE);
    }
    const int32_t gap = hasSuffix ? 6 : 0;
    const int32_t x0 = 120 - (hs.x + gap + ss.x) / 2;
    RaceUi::textOnBaseline(mRoot, Type::Huge, t, x0, 138, hs.x + 2, LV_TEXT_ALIGN_LEFT);
    if (hasSuffix) {
        RaceUi::textOnBaseline(mRoot, Type::Choice, suffix, x0 + hs.x + gap, 138, ss.x + 2,
                               LV_TEXT_ALIGN_LEFT);
    }
    RaceFormat::timeOfDay(t, sizeof(t), static_cast<uint16_t>(v.pickStartMin - 5), v.live.h12);
    RaceUi::text(mRoot, Type::Body, t, 60, 150, 120);

    Theme::hline(mRoot, 60, 180, 120);
    RaceUi::text(mRoot, Type::Caption, S::kSetStart, 120 - L::kLineW / 2, 186, L::kLineW);

    mButtons = std::make_unique<Btn>(mRoot);
    mButtons->set(Btn::WHITE, Btn::WHITE, Btn::AMBER, Btn::WHITE);
}

// -----------------------------------------------------------------------------

void WaitingScreen::build()
{
    const Race::View& v = mModel.race();
    Ui::Header header(mRoot, S::kStartsInHeader);

    char t[24];
    RaceFormat::duration(t, sizeof(t), v.live.secLeft);
    const lv_font_t* f = Theme::fitFont(t, L::kHeroW, { Theme::font(Type::Huge), Theme::font(Type::Big) });
    lv_obj_t* hero = Theme::label(mRoot, f, t, 120 - L::kHeroW / 2, 0, L::kHeroW);
    Theme::placeOnBaseline(hero, f, 112);

    RaceFormat::bellAt(t, sizeof(t), v.live.startMin, v.live.h12);
    RaceUi::text(mRoot, Type::Choice, t, 120 - L::kMomentSubW / 2, 122, L::kMomentSubW);

    Theme::hline(mRoot, 50, 156, 140);
    char setup[40];
    RaceFormat::setupLine(setup, sizeof(setup), v.setup);
    RaceUi::text(mRoot, Type::Caption, setup, 120 - L::kSetupLineW / 2, 164, L::kSetupLineW);

    // R2: the race menu (to cancel the start).
    mButtons = std::make_unique<Btn>(mRoot);
    mButtons->set(Btn::NONE, Btn::NONE, Btn::NONE, Btn::WHITE);
}

void WaitingScreen::onKey(uint8_t code)
{
    if (code == Key::R2) {
        mModel.ui().menuSel = 0;
        mModel.ui().holdFrom = static_cast<uint8_t>(ScreenId::RaceMenu);
        screens().goTo(ScreenId::RaceMenu);
    }
}

void WaitingScreen::onRaceUpdate()
{
    screens().refresh();
}
