/**
 ******************************************************************************
 * @file    RaceView.hpp
 * @brief   What the race screens show: plain data, no LVGL.
 *
 * The screens read only this. The service fills it (the race update message,
 * once a second); in the design gallery (BCKYRD_DESIGN_GALLERY) it holds
 * fixed sample values. The shared types (Setup, Live, Yard, Summary) are in
 * RaceTypes.hpp, which the service uses too.
 ******************************************************************************
 */

#ifndef RACE_VIEW_HPP
#define RACE_VIEW_HPP

#include <cstdint>

#include "RaceTypes.hpp"

namespace Race
{

/// Everything the race screens read.
struct View {
    Setup    setup;
    Live     live;
    bool     active      = false;  ///< a race is set up (waiting or running)
    Summary  summary;              ///< the race just ended
    Summary  lastRace;             ///< shown on Home
    bool     hasLastRace = false;
    uint16_t lastLaps    = 0;      ///< laps of the last race the lap list can show
    Yard     lap;                  ///< the lap list page on show
    uint16_t lapIndex    = 0;      ///< its index, from 0
    uint16_t lapCount    = 0;      ///< pages in the lap list
    bool     thisLap     = false;  ///< the page is THIS LAP (RUN, live)
    uint16_t nextStartMin = 8 * 60;   ///< "Next full hour" on New race
    uint16_t pickStartMin = 7 * 60;   ///< the start time picker's value
    uint16_t holdPermille = 0;        ///< hold to confirm: how far, 0 to 1000
    uint8_t  battery      = 0;        ///< the battery, %, under RUN and REST; 0: not known yet (not shown)
};

} // namespace Race

#endif // RACE_VIEW_HPP
