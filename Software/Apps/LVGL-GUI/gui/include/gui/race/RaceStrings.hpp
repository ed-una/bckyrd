/**
 ******************************************************************************
 * @file    RaceStrings.hpp
 * @brief   Every fixed string the race screens print.
 *
 * Tests/Host/Glyphs_test.cpp measures each one in the face and width it is
 * drawn in (gui/race/RaceLayout.hpp), so add a string here, never inline.
 ******************************************************************************
 */

#ifndef RACE_STRINGS_HPP
#define RACE_STRINGS_HPP

namespace RaceStrings
{

// Units and marks
inline constexpr const char* kKm      = "km";
inline constexpr const char* kMi      = "mi";
inline constexpr const char* kPerKm   = "/km";
inline constexpr const char* kPerMi   = "/mi";
inline constexpr const char* kNoValue = "---";

// Home
inline constexpr const char* kAppName   = "BCKYRD";
inline constexpr const char* kNoRaces   = "No races yet";
inline constexpr const char* kStartRace = "Start race";
inline constexpr const char* kLastRace  = "Last race";
inline constexpr const char* kSettings  = "Settings";

// Settings: names (the wheel) and values
inline constexpr const char* kSettingsHeader = "SETTINGS";
inline constexpr const char* kStartEvery = "Start every";
inline constexpr const char* kRaceLength = "Race length";
inline constexpr const char* kNoLimit   = "No limit";
inline constexpr const char* kTestRace  = "9 min (test)";
inline constexpr const char* kLapDistance = "Lap distance";
inline constexpr const char* kLapClose  = "Lap close";
inline constexpr const char* kGps       = "GPS";
inline constexpr const char* kGpsInRests = "GPS in rests";
inline constexpr const char* kVibration = "Vibration";
inline constexpr const char* kSound     = "Sound";
inline constexpr const char* kWarnings  = "Warnings";
inline constexpr const char* kUnits     = "Units";
inline constexpr const char* kRunAlerts = "Run alerts";
inline constexpr const char* kButtonOnly = "Button only";
inline constexpr const char* kAtDistance = "At distance";
inline constexpr const char* kOn        = "On";
inline constexpr const char* kOff       = "Off";
inline constexpr const char* kUnitsKm   = "km";
inline constexpr const char* kUnitsMi   = "miles";
inline constexpr const char* kPaceAndHr = "Pace and HR";
inline constexpr const char* kTestLap   = "3 min (test)";
inline constexpr const char* kR1Changes = "R1 changes";

// New race and the start time
inline constexpr const char* kNewRaceHeader = "NEW RACE";
inline constexpr const char* kStartNow    = "Start now";
inline constexpr const char* kAtTheBell   = "Press at the bell";
inline constexpr const char* kNextHour    = "Next full hour";
inline constexpr const char* kSetTime     = "Set start time";
inline constexpr const char* kPickATime   = "5 minute steps";
inline constexpr const char* kStartAtHeader = "START AT";
inline constexpr const char* kStartsInHeader = "STARTS IN";
inline constexpr const char* kSetStart    = "R1 sets the start";

// Racing
inline constexpr const char* kRun        = "RUN";
inline constexpr const char* kRest       = "REST";
inline constexpr const char* kPaceLabel  = "PACE";
inline constexpr const char* kNeedLabel  = "NEED";
inline constexpr const char* kHrLabel    = "HR";
inline constexpr const char* kNeed       = "Need";
inline constexpr const char* kKmLabel    = "KM";
inline constexpr const char* kMiLabel    = "MI";
inline constexpr const char* kNoGpsLabel = "NO GPS";
inline constexpr const char* kFindingLabel = "FINDING GPS";
inline constexpr const char* kLapsLabel  = "LAPS";
inline constexpr const char* kLastLabel  = "LAST";
inline constexpr const char* kBellLabel  = "BELL";
inline constexpr const char* kUnofficial = "UNOFFICIAL";
inline constexpr const char* kBatteryPct = "%u%%";   ///< under RUN's and REST's bottom row, in Header

// Full-screen moments
inline constexpr const char* k5Min       = "5 MIN";
inline constexpr const char* k1Min       = "1 MIN";
inline constexpr const char* kToTheBell  = "to the bell";
inline constexpr const char* kToFinish   = "to finish the lap";
inline constexpr const char* kBellIn     = "BELL IN";
inline constexpr const char* kGo         = "GO";
inline constexpr const char* kDone       = "DONE";
inline constexpr const char* kRestLabel  = "Rest";
inline constexpr const char* kOut        = "OUT";
inline constexpr const char* kNotFinished = "Lap %u not finished";
inline constexpr const char* kKeepGoing  = "Keep going";
inline constexpr const char* kUnofficialSub = "(unofficial)";
inline constexpr const char* kEndRace    = "End race";
inline constexpr const char* kRaceResumed = "Race resumed";
inline constexpr const char* kClockKept  = "Timed from the start";
// Charge in this rest: Title, as the Huge face has no C, H or R.
inline constexpr const char* kChargeIn   = "Charge in";
inline constexpr const char* kThisRest   = "this rest";
inline constexpr const char* kBatteryLine = "Battery %u%%";
// The red one adds "Charge now: below 5% the watch may miss R1." on three
// lines, narrow enough for the bottom of the round screen.
inline constexpr const char* kChargeNow1 = "Charge now:";
inline constexpr const char* kChargeNow2 = "below 5% the watch";
inline constexpr const char* kChargeNow3 = "may miss R1.";

// Race menu and hold to confirm
inline constexpr const char* kRaceHeader = "RACE";
inline constexpr const char* kResume     = "Resume";
inline constexpr const char* kEndAndSave = "End and save";
inline constexpr const char* kDiscard    = "Discard";
inline constexpr const char* kStillIn    = "I'm still in";   ///< only while OUT: the laps since count
inline constexpr const char* kClockRuns  = "Clock never stops";
inline constexpr const char* kHoldR1     = "Hold R1";
inline constexpr const char* kHoldToEnd  = "to end and save";
inline constexpr const char* kHoldToDiscard = "to discard";
inline constexpr const char* kHoldToStayIn = "to stay in";

// After the race
inline constexpr const char* kSummaryHeader = "SUMMARY";
inline constexpr const char* kLastRaceHeader = "LAST RACE";
inline constexpr const char* kFinished   = "FINISHED";   // also the FINISHED moment
inline constexpr const char* kLaps       = "laps";
inline constexpr const char* kTotal      = "TOTAL";
inline constexpr const char* kBest       = "BEST";
inline constexpr const char* kAverage    = "AVG";
inline constexpr const char* kAvgHr      = "AVG HR";
inline constexpr const char* kPlusUnofficial = "+%u unofficial";
inline constexpr const char* kRunRow     = "Run";
inline constexpr const char* kRestRow    = "Rest";
inline constexpr const char* kPaceRow    = "Pace";
inline constexpr const char* kHrRow      = "HR";
inline constexpr const char* kDistRow    = "Distance";
inline constexpr const char* kRunningTag = "RUNNING";
inline constexpr const char* kNotTimedTag = "NOT TIMED";   ///< counted by "I'm still in": no finish press
inline constexpr const char* kLap        = "lap";
inline constexpr const char* kThisLap    = "THIS LAP";
inline constexpr const char* kTimeRow    = "Time";

// Design gallery: the colour sheet
inline constexpr const char* kColoursHeader = "COLOURS";
inline constexpr const char* kWarnSwatch = "WARNING";
inline constexpr const char* kSelSwatch  = "SELECT";

} // namespace RaceStrings

#endif // RACE_STRINGS_HPP
