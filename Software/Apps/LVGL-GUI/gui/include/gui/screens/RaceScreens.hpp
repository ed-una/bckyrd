/**
 ******************************************************************************
 * @file    RaceScreens.hpp
 * @brief   BCKYRD's own screens, in the design system of Theme.hpp.
 *
 * Each draws what Model::race() holds when it is built. The screens that
 * show the race as it runs build themselves again once a second
 * (ScreenManager::refresh(), from onRaceUpdate()). In the design gallery
 * (BCKYRD_DESIGN_GALLERY) the model holds sample values and the gallery
 * takes every button, so no timer starts and no key reaches a screen.
 ******************************************************************************
 */

#ifndef RACE_SCREENS_HPP
#define RACE_SCREENS_HPP

#include <cstdint>
#include <memory>

#include "gui/screens/Screen.hpp"
#include "gui/widgets/RaceUi.hpp"
#include "gui/widgets/Ui.hpp"
#include "gui/widgets/Widgets.hpp"

/// A one-shot LVGL timer, deleted with its owner. Starts nothing in the
/// design gallery, where the pages must stay put.
class ScreenTimer
{
public:
    ScreenTimer() = default;
    ~ScreenTimer() { stop(); }
    ScreenTimer(const ScreenTimer&)            = delete;
    ScreenTimer& operator=(const ScreenTimer&) = delete;

    void start(uint32_t ms, void (*cb)(void* user), void* user);
    void stop();

private:
    static void timerCb(lv_timer_t* t);
    lv_timer_t* mTimer = nullptr;
    void (*mCb)(void*) = nullptr;
    void* mUser        = nullptr;
};

/// The race setup and the last race above the wheel menu: Start race, Last
/// race, Settings.
class HomeScreen : public Screen
{
public:
    HomeScreen(Model& model, uint8_t selected = 0) : Screen(model), mSelected(selected) {}
    void onHide() override;
    void onKey(uint8_t code) override;
    void onIdleTimeout() override { mModel.exitApp(); }
    void onRaceUpdate() override;

protected:
    void build() override;

private:
    uint8_t mSelected;
    std::unique_ptr<RaceUi::Wheel>     mWheel;
    std::unique_ptr<Widgets::Buttons>  mButtons;
    SDK::LVGL::WheelMenu::Item         mItems[3] {};
    char mSetup[40] {};
    char mLast[40] {};
};

/// The settings on the wheel, the selected one's value under its name. R1
/// changes the value in place.
class SettingsScreen : public Screen
{
public:
    static constexpr uint8_t kCount = 11;
    enum Item : uint8_t { StartEvery, RaceLength, LapDistance, LapClose, Gps, GpsRests, Vibration, Sound, Warnings,
                          Units, RunAlerts };
    SettingsScreen(Model& model, uint8_t selected) : Screen(model), mSelected(selected) {}
    void onHide() override;
    void onKey(uint8_t code) override;
    void onIdleTimeout() override { mModel.exitApp(); }

protected:
    void build() override;

private:
    /// The values, as R1 shows them.
    void fillValues();

    uint8_t mSelected;
    std::unique_ptr<RaceUi::Wheel>    mWheel;
    std::unique_ptr<Widgets::Buttons> mButtons;
    SDK::LVGL::WheelMenu::Item        mItems[kCount] {};
    char mValues[kCount][24] {};
};

/// How to start: now, at the next full hour, or at a time picked. Never
/// times out: runners wait in the corral with Start now selected.
class NewRaceScreen : public Screen
{
public:
    NewRaceScreen(Model& model, uint8_t selected) : Screen(model), mSelected(selected) {}
    void onHide() override;
    void onKey(uint8_t code) override;

protected:
    void build() override;

private:
    uint8_t mSelected;
    std::unique_ptr<RaceUi::Wheel>    mWheel;
    std::unique_ptr<Widgets::Buttons> mButtons;
    SDK::LVGL::WheelMenu::Item        mItems[3] {};
    char mNextHour[24] {};
};

/// The start time picker, in 5 minute steps. Never times out, as New race.
class StartTimeScreen : public Screen
{
public:
    using Screen::Screen;
    void onKey(uint8_t code) override;

protected:
    void build() override;

private:
    std::unique_ptr<Widgets::Buttons> mButtons;
};

/// Before a timed start: the countdown to the first bell.
class WaitingScreen : public Screen
{
public:
    using Screen::Screen;
    void onKey(uint8_t code) override;
    void onRaceUpdate() override;

protected:
    void build() override;

private:
    std::unique_ptr<Widgets::Buttons> mButtons;
};

/// RUN and REST: the race face.
class RaceScreen : public Screen
{
public:
    using Screen::Screen;
    void onKey(uint8_t code) override;
    void onRaceUpdate() override;

protected:
    void build() override;

private:
    void buildRun(const Race::View& v);
    void buildRest(const Race::View& v);
    /// The rule, and row 1: two big values with a divider between them.
    /// @p fullDivider: the divider runs on through row 2 (REST's two cells).
    void grid(const char* l1, const char* v1, const char* l2, const char* v2, bool fullDivider);
    /// REST's row 2: two smaller values.
    void gridRow2(const char* l1, const char* v1, const char* l2, const char* v2);
    /// The lap pill at the top, in the phase colour.
    void lapPill(const Race::View& v, int32_t y);

    std::unique_ptr<RaceUi::YardRing> mRing;
    std::unique_ptr<RaceUi::Pill>     mPill;
    std::unique_ptr<RaceUi::Pill>     mUndo;
    std::unique_ptr<Widgets::Buttons> mButtons;
};

/// One lap of the lap list (during and after the race), or THIS LAP: the
/// lap being run, live.
class LapScreen : public Screen
{
public:
    using Screen::Screen;
    void onKey(uint8_t code) override;
    void onRaceUpdate() override;
    void onLapPage() override;
    void onIdleTimeout() override;

protected:
    void build() override;

private:
    void buildThisLap(const Race::View& v);
    void buildPage(const Race::View& v);

    std::unique_ptr<Widgets::Buttons> mButtons;
    std::unique_ptr<RaceUi::Pill>     mTag;
};

/// The full-screen moments. The 5 and 1 minute warnings read "to finish
/// the lap" in RUN and "to the bell" otherwise.
class MomentScreen : public Screen
{
public:
    enum class Kind : uint8_t {
        FiveMin,     ///< 5 min to the bell
        OneMin,      ///< 1 min to the bell
        Countdown,   ///< the last 10 s before a bell
        Go,          ///< the bell: a new lap
        LapDone,     ///< the runner finished the lap
        Resumed,     ///< after a restart or a computer
        Finished,    ///< the last lap done and its Undo over (race length): the race is complete
        Charge,      ///< a rest begins with the battery under 40%: charge in this rest (amber)
        ChargeNow,   ///< ...under 20% (red), with the warning about the watch's own below 5%
    };
    MomentScreen(Model& model, Kind kind) : Screen(model), mKind(kind) {}
    void onShow() override;
    void onKey(uint8_t code) override;
    void onRaceUpdate() override;

protected:
    void build() override;

private:
    static void timeoutCb(void* user);

    Kind mKind;
    ScreenTimer mTimer;
    static uint32_t sShownAt;   ///< lv_tick when this moment first showed (kept across rebuilds)
    std::unique_ptr<Widgets::Buttons> mButtons;
    std::unique_ptr<Widgets::TimerRing> mRing;
    std::unique_ptr<RaceUi::Pill>     mPill;
    std::unique_ptr<Ui::Mark>         mMark;
};

/// OUT: the bell rang before the lap was finished. Keep going unofficially,
/// or end the race. When that was the race's last lap (race length) the race
/// is already over and saved: End race only, which opens the summary.
class OutScreen : public Screen
{
public:
    OutScreen(Model& model, uint8_t selected) : Screen(model), mSelected(selected) {}
    void onKey(uint8_t code) override;

protected:
    void build() override;

private:
    uint8_t mSelected;
    std::unique_ptr<Widgets::Buttons> mButtons;
};

/// R2 during the race: Resume, End and save, Discard. No pause. While OUT
/// (unofficial) "I'm still in" comes second.
class RaceMenuScreen : public Screen
{
public:
    RaceMenuScreen(Model& model, uint8_t selected) : Screen(model), mSelected(selected) {}
    void onHide() override;
    void onKey(uint8_t code) override;
    void onIdleTimeout() override { mModel.backToRace(); }

protected:
    void build() override;

private:
    uint8_t mSelected;
    std::unique_ptr<RaceUi::Wheel>    mWheel;
    std::unique_ptr<Widgets::Buttons> mButtons;
    /// What each wheel item does.
    enum class Choice : uint8_t { Resume, StillIn, End, Discard };
    Choice  mChoices[4] {};
    uint8_t mCount = 0;
    SDK::LVGL::WheelMenu::Item        mItems[4] {};
};

/// Hold R1 to end and save, to discard, or to stay in the race. Letting go before the ring is
/// full goes back to where the hold started.
class HoldScreen : public Screen
{
public:
    static constexpr uint32_t kHoldMs = 1500;
    enum class Action : uint8_t { End, Discard, StillIn };
    HoldScreen(Model& model, Action action) : Screen(model), mAction(action) {}
    ~HoldScreen() override;
    void onShow() override;
    void onKey(uint8_t code) override;
    void onSuspend() override { cancel(); }
    void onIdleTimeout() override { cancel(); }

protected:
    void build() override;

private:
    static void animCb(void* var, int32_t permille);
    static void doneCb(lv_anim_t* a);
    void show(uint16_t permille);
    void cancel();

    Action mAction;
    bool mDone    = false;
    bool mRunning = false;
    lv_obj_t* mNumber = nullptr;
    std::unique_ptr<Widgets::TimerRing> mRing;
    std::unique_ptr<Widgets::Buttons>   mButtons;
};

/// The race summary, after the race or from Home's Last race.
class SummaryScreen : public Screen
{
public:
    SummaryScreen(Model& model, bool lastRace) : Screen(model), mLastRace(lastRace) {}
    void onKey(uint8_t code) override;
    void onRaceUpdate() override;

protected:
    void build() override;

private:
    bool mLastRace;
    std::unique_ptr<RaceUi::Pill>     mStatus;
    std::unique_ptr<Widgets::Buttons> mButtons;
};

/// Design gallery only: the palette and what each colour means.
class ColourSheetScreen : public Screen
{
public:
    using Screen::Screen;

protected:
    void build() override;

private:
    std::unique_ptr<RaceUi::Pill> mSwatches[6];
};

#endif // RACE_SCREENS_HPP
