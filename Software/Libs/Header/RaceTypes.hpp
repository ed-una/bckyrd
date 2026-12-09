/**
 ******************************************************************************
 * @file    RaceTypes.hpp
 * @brief   The race data the service and the screens share: plain data, no
 *          LVGL and no kernel.
 *
 * All distances are metres in 32 bits, all times whole seconds. The words a
 * runner reads are "lap" and "laps"; inside the code a lap is still called a
 * yard in places (yardSec, yardsDone), which is the same thing.
 ******************************************************************************
 */

#ifndef RACE_TYPES_HPP
#define RACE_TYPES_HPP

#include <cstddef>
#include <cstdint>

namespace Race
{

enum class Phase : uint8_t {
    Ready,      ///< no race yet
    Waiting,    ///< a timed start is coming
    Run,        ///< in a lap, not finished
    Rest,       ///< lap finished, waiting for the next bell
    Finished,   ///< the runner ended the race
    Out,        ///< the bell rang before the lap was finished (the OUT screen)
};

enum class Gps : uint8_t { Off, Searching, Fix };

enum class LapClose : uint8_t { Button, AtDistance };

/// The race settings, as saved. The race state file keeps them as they are,
/// so the layout is fixed (see the static_asserts below): raceMin sits in
/// what was the padding after yardMin, and gpsInRests in the last byte, which
/// was padding too.
struct Setup {
    uint16_t yardMin    = 60;      ///< "Start every", minutes
    uint16_t raceMin    = 0;       ///< "Race length", minutes; 0: no limit
    uint32_t loopM      = 6706;    ///< "Lap distance": the official yard, 4.1667 mi
    LapClose lapClose   = LapClose::Button;
    bool     gps        = true;
    bool     vibration  = true;
    bool     sound      = true;
    bool     warnings   = true;
    bool     imperial   = false;
    bool     unitsSet   = false;   ///< false: imperial follows the watch's own setting
    bool     gpsInRests = false;   ///< "GPS in rests": false switches the receiver off in a rest, to save battery
};
static_assert(sizeof(Setup) == 16, "Setup is saved in the race state file as it is");
static_assert(offsetof(Setup, raceMin) == 2 && offsetof(Setup, loopM) == 4, "the saved layout");
static_assert(offsetof(Setup, gpsInRests) == 15, "the saved layout");

/// One lap: one page of the lap list.
struct Yard {
    uint16_t number   = 0;
    uint32_t runSec   = 0;      ///< bell to finish (the whole lap if not finished)
    uint32_t restSec  = 0;      ///< finish to the next bell
    uint32_t distM    = 0;
    uint16_t avgHr    = 0;      ///< 0: no heart rate
    bool     official = true;   ///< false after OUT (kept going unofficially)
    bool     closed   = true;   ///< false: not finished (in progress, or the bell came first)
    bool     running  = false;  ///< the lap in progress
    bool     timed    = true;   ///< false: counted as finished by "I'm still in", with no finish press (NOT TIMED)
};

/// A race's totals, for the summary and Last race.
struct Summary {
    uint16_t yards     = 0;    ///< official laps finished
    uint16_t extra     = 0;    ///< unofficial laps finished after OUT
    bool     out       = false;
    uint32_t totalSec  = 0;
    uint32_t totalM    = 0;
    uint32_t bestSec   = 0;    ///< fastest lap run
    uint32_t avgSec    = 0;    ///< average lap run
    uint16_t avgHr     = 0;    ///< 0: none
    uint16_t day       = 0;    ///< date of the race, day of the month
    uint8_t  month     = 0;    ///< 1 to 12
};

/// The race as it is now: sent by the service once a second.
struct Live {
    Phase    phase      = Phase::Ready;
    uint16_t yard       = 0;       ///< the lap being run, or just finished in REST
    uint32_t secLeft    = 0;       ///< to the next bell (or the start)
    uint32_t yardSec    = 3600;    ///< the lap time in seconds ("Start every")
    uint32_t runSec     = 0;       ///< RUN: since the bell. REST: the run time of the lap just finished
    uint32_t restSec    = 0;       ///< REST: since the finish
    uint32_t distM      = 0;       ///< this lap's distance so far (to the finish in REST)
    uint32_t paceSkm    = 0;       ///< current pace (smoothed), s per km; 0: none
    uint32_t needSkm    = 0;       ///< pace needed to finish the lap in time, s per km; 0: none
    uint16_t hr         = 0;       ///< 0: none
    uint16_t lapHr      = 0;       ///< this lap's average heart rate; 0: none
    Gps      gps        = Gps::Fix;
    bool     unofficial = false;   ///< running on after OUT
    uint8_t  undoSec    = 0;       ///< seconds left to undo a finish; 0: no undo
    bool     h12        = false;   ///< the watch shows a 12-hour clock
    uint16_t yardsDone  = 0;       ///< official laps finished
    uint16_t lapsKept   = 0;       ///< laps ended so far, in the lap list
    uint32_t raceSec    = 0;       ///< since the start
    uint32_t raceM      = 0;       ///< the whole race's distance
    uint16_t startMin   = 7 * 60;  ///< start time of day, minutes after midnight
    uint16_t bellMin    = 8 * 60;  ///< the next bell, time of day in minutes
    uint16_t lastLap    = 0;       ///< the race's last lap ("Race length"); 0: no limit
};

/// What the service tells the screens has just happened (one per message).
enum class Event : uint8_t {
    None,
    FiveMin,     ///< 5 minutes to the bell (or the start)
    OneMin,      ///< 1 minute to the bell
    Countdown,   ///< one of the last 10 seconds
    Go,          ///< the bell: a new lap (or the start)
    LapDone,     ///< the runner finished the lap (button or at distance)
    Undone,      ///< the finish was undone
    Out,         ///< the bell rang before the lap was finished
    Resumed,     ///< the race was picked up again after a restart or a computer
    Started,     ///< a race was set up (now or timed)
    Ended,       ///< the race ended and was saved; the summary follows
    Discarded,   ///< the race was thrown away
    Finished,    ///< the last lap was finished and its Undo is over: the race is complete, and being saved
    Charge,      ///< the start of a rest with the battery under 40% and not charging
    ChargeNow,   ///< the same, under 20%
    StillIn,     ///< "I'm still in": the OUT was undone, the laps since count as official
};

} // namespace Race

#endif // RACE_TYPES_HPP
