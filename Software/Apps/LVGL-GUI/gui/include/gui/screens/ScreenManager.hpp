/**
 ******************************************************************************
 * @file    ScreenManager.hpp
 * @brief   Owns the active screen and switches between them.
 *
 * A switch is requested with goTo() and performed on the next
 * lv_timer_handler() pass (via lv_async_call), never inside the event or
 * message callback that asked for it, so the requesting screen is not deleted
 * under its own feet. Screens are built on entry and destroyed on exit.
 * refresh() builds the screen on show again, for the ones that show the race
 * as it runs (once a second).
 ******************************************************************************
 */

#ifndef SCREEN_MANAGER_HPP
#define SCREEN_MANAGER_HPP

#include <cstdint>

class Model;
class Screen;

enum class ScreenId : uint8_t {
    Home,
    Settings,
    NewRace,
    StartTime,
    Waiting,
    Race,          ///< RUN or REST
    Lap,           ///< the lap list, and THIS LAP
    FiveMin,
    OneMin,
    Countdown,
    Go,
    LapDone,
    Resumed,
    Finished,      ///< the last lap done: the race is complete (race length)
    Charge,        ///< charge in this rest (battery under 40%)
    ChargeNow,     ///< ...on red (under 20%)
    Out,
    RaceMenu,
    HoldEnd,
    HoldDiscard,
    HoldStillIn,   ///< "I'm still in"
    Summary,       ///< the race just ended
    LastRace,
    // Settings > Run alerts
    MenuRunAlerts,
    MenuRunPace,
    MenuRunHr,
    MenuRunPaceLimit,
    MenuRunAlertPicker,
    MenuRunHrList,
    MenuRunAlertSaved,
    RunAlert,      ///< a pace or heart-rate alert, over the race
    // Design gallery (BCKYRD_DESIGN_GALLERY): the current gallery page
    Gallery,
};

class ScreenManager
{
public:
    static ScreenManager& instance();

    /// Bind the model and show the first screen.
    void start(Model& model, ScreenId first);

    /// Request a switch; performed on the next frame. False if LVGL had no
    /// room to schedule it; the next goTo() tries again.
    bool goTo(ScreenId id);

    /// Build the screen on show again (after a switch already asked for, if any).
    bool refresh();

    /// The screen on show, or the one a switch is about to show.
    ScreenId current() const { return mPendingSet ? mPending : mCurrentId; }

    /// During onShow(): true if the screen was built again in place of
    /// itself (refresh()), so a timer it started on entry carries on.
    bool rebuilt() const { return mRebuilt; }

private:
    ScreenManager() = default;

    static void asyncCb(void* user);
    void switchNow(ScreenId id);
    Screen* create(ScreenId id);

    Model*   mModel     = nullptr;
    Screen*  mCurrent   = nullptr;
    ScreenId mCurrentId = ScreenId::Home;
    ScreenId mPending   = ScreenId::Home;
    bool     mPendingSet = false;
    bool     mRebuilt    = false;
};

#endif // SCREEN_MANAGER_HPP
