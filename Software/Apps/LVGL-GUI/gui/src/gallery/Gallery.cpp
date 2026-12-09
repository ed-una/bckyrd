/**
 ******************************************************************************
 * @file    Gallery.cpp
 * @brief   The design gallery's pages and their sample values (see the header).
 *
 * The samples are realistic worst cases, so every screen is seen with its
 * widest text: lap 37 (and 39 unofficial), 24:31:06 and 248.12 km for the
 * race, 2496 m to go, heart rate 187, miles as well as km.
 ******************************************************************************
 */

#include "gui/gallery/Gallery.hpp"

#define LOG_MODULE_PRX      "Gallery"
#define LOG_MODULE_LEVEL    LOG_LEVEL_INFO
#include "SDK/UnaLogger/Logger.h"
#include "SDK/GUI/Button.hpp"

#include "gui/model/Model.hpp"
#include "gui/screens/RaceScreens.hpp"
#include "gui/screens/ScreenManager.hpp"
#include "gui/screens/MenuRunAlertsScreen.hpp"
#include "gui/screens/MenuRunLimitsScreen.hpp"
#include "gui/screens/MenuRunPaceLimitScreen.hpp"
#include "gui/screens/RunAlertPickerScreen.hpp"
#include "gui/screens/MenuRunHrListScreen.hpp"
#include "gui/screens/RunAlertSavedScreen.hpp"
#include "gui/screens/TrackRunAlertScreen.hpp"

namespace Gallery
{
namespace
{

const char* const kNames[] = {
#define BCKYRD_GALLERY_NAME(id, name) name,
    BCKYRD_GALLERY_PAGES(BCKYRD_GALLERY_NAME)
#undef BCKYRD_GALLERY_NAME
};
constexpr uint16_t kCount = static_cast<uint16_t>(Page::Count);
static_assert(sizeof(kNames) / sizeof(kNames[0]) == kCount, "one name per page");

uint16_t sPage = 0;

constexpr uint32_t mmss(uint32_t m, uint32_t s) { return m * 60u + s; }

/// The race as it stands in lap 37 of a 60 minute race, 12:39 in.
void base(Race::View& v)
{
    v = Race::View{};
    v.active = true;   // a race is on (OUT offers Keep going); the last lap's OUT clears it
    Race::Live& l = v.live;
    l.phase     = Race::Phase::Run;
    l.yard      = 37;
    l.yardSec   = 3600;
    l.secLeft   = mmss(47, 21);
    l.runSec    = l.yardSec - l.secLeft;   // 12:39 since the bell
    l.distM     = 1712;
    l.paceSkm   = mmss(7, 23);
    l.needSkm   = mmss(9, 29);
    l.hr        = 187;
    l.gps       = Race::Gps::Fix;
    l.yardsDone = 36;
    l.raceSec   = 36u * 3600u + l.runSec;
    l.raceM     = 36u * 6706u + l.distM;
    l.startMin  = 7 * 60;
    l.bellMin   = 8 * 60;

    Race::Summary& s = v.summary;
    s.yards    = 37;
    s.totalSec = 24u * 3600u + mmss(31, 6);   // 24:31:06
    s.totalM   = 248122;                       // 248.12 km
    s.bestSec  = mmss(49, 10);
    s.avgSec   = mmss(56, 20);
    s.avgHr    = 142;
    s.day      = 6;
    s.month    = 12;

    v.lastRace       = s;
    v.lastRace.out   = true;
    v.hasLastRace    = true;

    v.lap.number  = 12;
    v.lap.runSec  = mmss(52, 10);
    v.lap.restSec = mmss(7, 50);
    v.lap.distM   = 6706;
    v.lap.avgHr   = 142;
    v.lapCount    = 37;
    v.lapIndex    = 11;
    v.lastLaps    = 37;

    v.nextStartMin = 8 * 60;
    v.pickStartMin = 7 * 60;
    v.holdPermille = 400;
    v.battery      = 100;   // the widest
}

/// REST after a lap run in @p runSec (52:10 unless given).
void rest(Race::View& v, uint32_t secLeft, uint8_t undo, uint32_t runSec = 52u * 60u + 10u)
{
    v.live.phase     = Race::Phase::Rest;
    v.live.runSec    = runSec;
    v.live.secLeft   = secLeft;
    v.live.yardsDone = 37;
    v.live.hr        = 112;
    v.live.undoSec   = undo;
}

Screen* page(Model& m, Page p)
{
    using MK = MomentScreen::Kind;
    using SI = SettingsScreen::Item;
    Race::View& v = m.race();
    base(v);

    switch (p) {
        case Page::Colours:          return new ColourSheetScreen(m);
        case Page::Home:             return new HomeScreen(m);
        case Page::HomeNoRaces:      v.hasLastRace = false; return new HomeScreen(m);
        case Page::HomeMiles:        v.setup.imperial = true; return new HomeScreen(m);
        // 4 km every 60 minutes for 24 hours.
        case Page::HomeRaceLength:
            v.setup.loopM   = 4000;
            v.setup.raceMin = 24 * 60;
            return new HomeScreen(m);
        // A long race line in miles, and a three-digit last race.
        case Page::HomeRaceLengthMi:
            v.setup.yardMin  = 45;
            v.setup.raceMin  = 48 * 60;
            v.setup.imperial = true;
            v.lastRace.yards = 192;
            return new HomeScreen(m);
        // The widest race line of all (the glyph test's worst case).
        case Page::HomeRaceLengthWide:
            v.setup.yardMin = 45;
            v.setup.raceMin = 48 * 60;
            return new HomeScreen(m);

        case Page::SetStartEvery:    return new SettingsScreen(m, SI::StartEvery);
        case Page::SetRaceNoLimit:   return new SettingsScreen(m, SI::RaceLength);
        case Page::SetRace6:         v.setup.raceMin = 6 * 60; return new SettingsScreen(m, SI::RaceLength);
        case Page::SetRace12:        v.setup.raceMin = 12 * 60; return new SettingsScreen(m, SI::RaceLength);
        case Page::SetRace24:        v.setup.raceMin = 24 * 60; return new SettingsScreen(m, SI::RaceLength);
        case Page::SetRace36:        v.setup.raceMin = 36 * 60; return new SettingsScreen(m, SI::RaceLength);
        case Page::SetRace48:        v.setup.raceMin = 48 * 60; return new SettingsScreen(m, SI::RaceLength);
        case Page::SetLapDistance:   return new SettingsScreen(m, SI::LapDistance);
        case Page::SetLapDistMiles:  v.setup.imperial = true; return new SettingsScreen(m, SI::LapDistance);
        case Page::SetLapClose:      return new SettingsScreen(m, SI::LapClose);
        case Page::SetLapAtDistance:
            v.setup.lapClose = Race::LapClose::AtDistance;
            return new SettingsScreen(m, SI::LapClose);
        case Page::SetGps:           return new SettingsScreen(m, SI::Gps);
        case Page::SetGpsRests:      return new SettingsScreen(m, SI::GpsRests);
        case Page::SetVibration:     return new SettingsScreen(m, SI::Vibration);
        case Page::SetSound:         return new SettingsScreen(m, SI::Sound);
        case Page::SetWarnings:      v.setup.warnings = false; return new SettingsScreen(m, SI::Warnings);
        case Page::SetUnits:         return new SettingsScreen(m, SI::Units);
        case Page::SetUnitsMiles:    v.setup.imperial = true; return new SettingsScreen(m, SI::Units);
        case Page::SetRunAlerts:     return new SettingsScreen(m, SI::RunAlerts);

        case Page::NewStartNow:      return new NewRaceScreen(m, 0);
        case Page::NewNextHour:      return new NewRaceScreen(m, 1);
        case Page::NewSetTime:       return new NewRaceScreen(m, 2);
        case Page::StartTime:        return new StartTimeScreen(m);
        case Page::StartTime12h:     v.live.h12 = true; return new StartTimeScreen(m);
        case Page::Waiting:
            v.live.phase   = Race::Phase::Waiting;
            v.live.secLeft = mmss(12, 34);
            return new WaitingScreen(m);

        case Page::Run:              return new RaceScreen(m);
        case Page::RunNoGps:         v.live.gps = Race::Gps::Off; return new RaceScreen(m);
        case Page::RunFindingGps:    v.live.gps = Race::Gps::Searching; return new RaceScreen(m);
        case Page::RunAtDistance:
            v.setup.lapClose = Race::LapClose::AtDistance;
            v.live.distM     = 6706 - 2496;
            return new RaceScreen(m);
        case Page::RunLastMinute:
            v.live.secLeft = 48;
            v.live.runSec  = v.live.yardSec - v.live.secLeft;
            v.live.distM   = 6420;
            v.live.paceSkm = mmss(7, 41);
            v.live.needSkm = mmss(2, 48);
            return new RaceScreen(m);
        case Page::RunMiles:         v.setup.imperial = true; return new RaceScreen(m);
        // Past any record: the total must still fit (Choice, if not Action).
        case Page::RunBigTotal:      v.live.raceM = 1248120; return new RaceScreen(m);
        case Page::RunUnofficial:
            v.live.yard       = 39;
            v.live.unofficial = true;
            v.live.yardsDone  = 37;
            return new RaceScreen(m);
        case Page::RunBatteryLow:    v.battery = 7; return new RaceScreen(m);

        case Page::ThisLap:
        case Page::ThisLapMiles:
            v.setup.imperial = p == Page::ThisLapMiles;
            v.thisLap  = true;
            v.lapIndex = 36;
            v.lapCount = 37;
            return new LapScreen(m);

        case Page::LapDone:
            rest(v, mmss(7, 50), 10);
            return new MomentScreen(m, MK::LapDone);
        // Lap 24 of 24: no Rest line, no R2 back to a REST.
        case Page::LapDoneLast:
            rest(v, mmss(7, 50), 10);
            v.live.yard    = 24;
            v.live.lastLap = 24;
            return new MomentScreen(m, MK::LapDone);
        // The race complete: as the service sends it, after lap 24's Undo.
        case Page::Finished:
            v.active          = false;
            v.live.phase      = Race::Phase::Finished;
            v.live.yard       = 24;
            v.live.lastLap    = 24;
            v.live.yardsDone  = 24;
            v.live.raceSec    = 23u * 3600u + mmss(52, 10);
            return new MomentScreen(m, MK::Finished);
        // The worst case: 48 hours of 15 minute laps, finished in the last second.
        case Page::FinishedLong:
            v.active          = false;
            v.live.phase      = Race::Phase::Finished;
            v.live.yard       = 192;
            v.live.lastLap    = 192;
            v.live.yardsDone  = 192;
            v.live.raceSec    = 48u * 3600u - 1u;
            return new MomentScreen(m, MK::Finished);
        case Page::RestUndo:         rest(v, mmss(7, 42), 8); return new RaceScreen(m);
        // 49:10 run, 6:30 into the rest: the ring shows both parts.
        case Page::Rest:             rest(v, mmss(4, 20), 0, mmss(49, 10)); return new RaceScreen(m);
        case Page::RestLastMinute:   rest(v, 42, 0, mmss(49, 10)); return new RaceScreen(m);
        case Page::RestBatteryLow:
            rest(v, mmss(4, 20), 0, mmss(49, 10));
            v.battery = 7;
            return new RaceScreen(m);
        // At the start of a rest, as the Undo ends: 38% amber, 14% red.
        case Page::Charge:           rest(v, mmss(7, 40), 0); v.battery = 38; return new MomentScreen(m, MK::Charge);
        case Page::ChargeNow:        rest(v, mmss(7, 40), 0); v.battery = 14; return new MomentScreen(m, MK::ChargeNow);

        case Page::LapInRace:
            v.lap.number = 36;
            v.lapIndex   = 35;
            return new LapScreen(m);

        case Page::Warn5Rest:        rest(v, 300, 0); return new MomentScreen(m, MK::FiveMin);
        case Page::Warn5Run:         v.live.secLeft = 300; v.live.needSkm = mmss(7, 28); return new MomentScreen(m, MK::FiveMin);
        case Page::Warn1Rest:        rest(v, 60, 0); return new MomentScreen(m, MK::OneMin);
        case Page::Warn1Run:         v.live.secLeft = 60; v.live.needSkm = mmss(4, 12); return new MomentScreen(m, MK::OneMin);
        case Page::Countdown:        rest(v, 7, 0); return new MomentScreen(m, MK::Countdown);
        // Lap 24 of 24, still running: the bell starts no lap.
        case Page::CountdownLast:
            v.live.yard    = 24;
            v.live.lastLap = 24;
            v.live.secLeft = 7;
            return new MomentScreen(m, MK::Countdown);
        case Page::Go:               v.live.yard = 38; return new MomentScreen(m, MK::Go);
        case Page::OutKeepGoing:     return new OutScreen(m, 0);
        case Page::OutEndRace:       return new OutScreen(m, 1);
        // The end bell caught lap 24 of 24: the race is over, End race only.
        case Page::OutLastLap:
            v.active         = false;
            v.live.phase     = Race::Phase::Finished;
            v.live.yard      = 24;
            v.live.lastLap   = 24;
            v.live.yardsDone = 23;
            return new OutScreen(m, 1);

        case Page::MenuResume:       return new RaceMenuScreen(m, 0);
        case Page::MenuEnd:          return new RaceMenuScreen(m, 1);
        case Page::MenuDiscard:      return new RaceMenuScreen(m, 2);
        // OUT at lap 38, running lap 39 unofficially: "I'm still in" is offered.
        case Page::MenuStillIn:
            v.live.yard       = 39;
            v.live.unofficial = true;
            v.live.yardsDone  = 37;
            return new RaceMenuScreen(m, 1);
        case Page::HoldEnd:          return new HoldScreen(m, HoldScreen::Action::End);
        case Page::HoldDiscard:      return new HoldScreen(m, HoldScreen::Action::Discard);
        case Page::HoldStillIn:      return new HoldScreen(m, HoldScreen::Action::StillIn);
        case Page::Resumed:          return new MomentScreen(m, MK::Resumed);

        case Page::Summary:          return new SummaryScreen(m, false);
        case Page::SummaryOut:
            v.summary.out   = true;
            v.summary.extra = 2;
            return new SummaryScreen(m, false);
        case Page::LapAfter:         v.lapIndex = 11; return new LapScreen(m);
        case Page::LapUnofficial:
            v.lap.number   = 39;
            v.lapCount     = 39;
            v.lapIndex     = 38;
            v.lap.official = false;
            v.lap.runSec   = mmss(58, 2);
            v.lap.restSec  = mmss(1, 58);
            return new LapScreen(m);
        // The lap the watch went flat in, counted by "I'm still in".
        case Page::LapNotTimed:
            v.lap.number = 13;
            v.lapIndex   = 12;
            v.lap.timed  = false;
            v.lap.distM  = 3863;
            return new LapScreen(m);
        case Page::LastRace:         return new SummaryScreen(m, true);

        case Page::AlertsMenu:       return new MenuRunAlertsScreen(m);
        case Page::AlertsPace:       return new MenuRunLimitsScreen(m, MenuRunLimitsScreen::Kind::Pace);
        case Page::AlertsHr:         return new MenuRunLimitsScreen(m, MenuRunLimitsScreen::Kind::HeartRate);
        // The alert pages read the field the menus chose before them: set it
        // here as they would. (Left on its first value, run time, the HR list
        // would be thousands of rows: more than the watch's memory.)
        case Page::AlertsPaceLimit:
            m.setRunAlertField(RunAlerts::Field::PaceSlow);
            return new MenuRunPaceLimitScreen(m);
        case Page::AlertsPicker:
            m.setRunAlertField(RunAlerts::Field::PaceSlow);
            return new RunAlertPickerScreen(m);
        case Page::AlertsHrList:
            m.setRunAlertField(RunAlerts::Field::HrHigh);
            return new MenuRunHrListScreen(m);
        case Page::AlertsSaved:
            m.setRunAlertField(RunAlerts::Field::HrHigh);
            return new RunAlertSavedScreen(m);
        case Page::AlertsInRun:      return new TrackRunAlertScreen(m);

        case Page::Count:            break;
    }
    return new ColourSheetScreen(m);
}

} // namespace

Screen* make(Model& model)
{
    LOG_INFO("Gallery page %u of %u: %s\n", unsigned(sPage + 1), unsigned(kCount), kNames[sPage]);
    return page(model, static_cast<Page>(sPage));
}

bool handleKey(uint8_t code)
{
    namespace B = SDK::GUI::Button;
    int32_t step = 0;
    switch (code) {
        case B::L1: step = -1;  break;
        case B::L2: step = 1;   break;
        case B::R1: step = 10;  break;
        case B::R2: step = -10; break;
        default:    return true;   // presses, releases, holds: taken, nothing to do
    }
    int32_t next = (static_cast<int32_t>(sPage) + step) % kCount;
    if (next < 0) {
        next += kCount;
    }
    sPage = static_cast<uint16_t>(next);
    ScreenManager::instance().goTo(ScreenId::Gallery);
    return true;
}

const char* pageName()
{
    return kNames[sPage];
}

} // namespace Gallery
