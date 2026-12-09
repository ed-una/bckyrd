/**
 ******************************************************************************
 * @file    GalleryPages.hpp
 * @brief   The design gallery's pages, in order: X(id, "file-name").
 *
 * Gallery.cpp builds each page; Design/gallery/make_gallery_script.py reads
 * this list to write the una_watch script that screenshots every page, so
 * keep one X(...) per line.
 ******************************************************************************
 */

#ifndef GALLERY_PAGES_HPP
#define GALLERY_PAGES_HPP

#define BCKYRD_GALLERY_PAGES(X) \
    X(Colours,          "colours") \
    X(Home,             "home") \
    X(HomeNoRaces,      "home-no-races") \
    X(HomeMiles,        "home-miles") \
    X(HomeRaceLength,   "home-race-length") \
    X(HomeRaceLengthMi, "home-race-length-miles") \
    X(HomeRaceLengthWide, "home-race-length-widest") \
    X(SetStartEvery,    "settings-start-every") \
    X(SetRaceNoLimit,   "settings-race-length-no-limit") \
    X(SetRace6,         "settings-race-length-6-h") \
    X(SetRace12,        "settings-race-length-12-h") \
    X(SetRace24,        "settings-race-length-24-h") \
    X(SetRace36,        "settings-race-length-36-h") \
    X(SetRace48,        "settings-race-length-48-h") \
    X(SetLapDistance,   "settings-lap-distance") \
    X(SetLapDistMiles,  "settings-lap-distance-miles") \
    X(SetLapClose,      "settings-lap-close") \
    X(SetLapAtDistance, "settings-lap-close-at-distance") \
    X(SetGps,           "settings-gps") \
    X(SetGpsRests,      "settings-gps-in-rests") \
    X(SetVibration,     "settings-vibration") \
    X(SetSound,         "settings-sound") \
    X(SetWarnings,      "settings-warnings-off") \
    X(SetUnits,         "settings-units") \
    X(SetUnitsMiles,    "settings-units-miles") \
    X(SetRunAlerts,     "settings-run-alerts") \
    X(NewStartNow,      "new-race-start-now") \
    X(NewNextHour,      "new-race-next-hour") \
    X(NewSetTime,       "new-race-set-time") \
    X(StartTime,        "start-time-picker") \
    X(StartTime12h,     "start-time-picker-12h") \
    X(Waiting,          "waiting-timed-start") \
    X(Run,              "run") \
    X(RunNoGps,         "run-no-gps") \
    X(RunFindingGps,    "run-finding-gps") \
    X(RunAtDistance,    "run-at-distance") \
    X(RunLastMinute,    "run-last-minute") \
    X(RunMiles,         "run-miles") \
    X(RunBigTotal,      "run-total-1000-km") \
    X(RunUnofficial,    "run-unofficial") \
    X(RunBatteryLow,    "run-battery-7") \
    X(ThisLap,          "this-lap") \
    X(ThisLapMiles,     "this-lap-miles") \
    X(LapDone,          "lap-done") \
    X(LapDoneLast,      "lap-done-last-lap") \
    X(Finished,         "finished") \
    X(FinishedLong,     "finished-192-laps") \
    X(RestUndo,         "rest-undo") \
    X(Rest,             "rest") \
    X(RestLastMinute,   "rest-last-minute") \
    X(RestBatteryLow,   "rest-battery-7") \
    X(Charge,           "charge-in-this-rest") \
    X(ChargeNow,        "charge-now") \
    X(LapInRace,        "lap-list-in-race") \
    X(Warn5Rest,        "warning-5-min-rest") \
    X(Warn5Run,         "warning-5-min-run") \
    X(Warn1Rest,        "warning-1-min-rest") \
    X(Warn1Run,         "warning-1-min-run") \
    X(Countdown,        "countdown-10-s") \
    X(CountdownLast,    "countdown-last-lap") \
    X(Go,               "go") \
    X(OutKeepGoing,     "out-keep-going") \
    X(OutEndRace,       "out-end-race") \
    X(OutLastLap,       "out-last-lap") \
    X(MenuResume,       "race-menu-resume") \
    X(MenuEnd,          "race-menu-end-and-save") \
    X(MenuDiscard,      "race-menu-discard") \
    X(MenuStillIn,      "race-menu-still-in") \
    X(HoldEnd,          "hold-end-and-save") \
    X(HoldDiscard,      "hold-discard") \
    X(HoldStillIn,      "hold-still-in") \
    X(Resumed,          "race-resumed") \
    X(Summary,          "summary-finished") \
    X(SummaryOut,       "summary-out") \
    X(LapAfter,         "lap-list-after") \
    X(LapUnofficial,    "lap-list-unofficial") \
    X(LapNotTimed,      "lap-list-not-timed") \
    X(LastRace,         "last-race") \
    X(AlertsMenu,       "run-alerts-menu") \
    X(AlertsPace,       "run-alerts-pace") \
    X(AlertsHr,         "run-alerts-hr") \
    X(AlertsPaceLimit,  "run-alerts-pace-limit") \
    X(AlertsPicker,     "run-alerts-picker") \
    X(AlertsHrList,     "run-alerts-hr-list") \
    X(AlertsSaved,      "run-alerts-saved") \
    X(AlertsInRun,      "run-alert-in-race")

#endif // GALLERY_PAGES_HPP
