/**
 ******************************************************************************
 * @file    Model.hpp
 * @brief   The screens' side of BCKYRD: what the service last sent, the
 *          requests back to it, and which screen a race event brings up.
 *
 * The race itself runs in the service. The model keeps Race::View (what the
 * race screens draw) up to date from its messages, and turns each event it
 * reports (a warning, the bell, a lap finished, OUT) into a screen switch.
 ******************************************************************************
 */

#ifndef MODEL_HPP
#define MODEL_HPP

#include <cstdint>
#include <ctime>

#include "SDK/Kernel/Kernel.hpp"
#include "SDK/Interfaces/IGuiLifeCycleCallback.hpp"
#include "SDK/Interfaces/ICustomMessageHandler.hpp"
#include "SDK/Utils/Utils.hpp"
#include "SDK/GUI/Config.hpp"
#include "SDK/GUI/Button.hpp"

#include "Commands.hpp"
#include "Settings.hpp"
#include "Track.hpp"
#include "RunAlertsPickers.hpp"
#include "AppMenu.hpp"
#include "gui/race/RaceView.hpp"

namespace App::Config
{
constexpr uint32_t kFrameRate          = SDK::GUI::Config::kFrameRate;
constexpr uint32_t kMenuAnimationMs    = 400;                                    // wheel slide
constexpr uint32_t kScreenTimeoutSteps = SDK::Utils::secToTicks(30, kFrameRate);  // 30 s
constexpr uint8_t  kHrThresholdsCount  = CustomMessage::kHrThresholdsCount;
} // namespace App::Config

enum class ScreenId : uint8_t;
class ModelListener;

class Model : public SDK::Interface::IGuiLifeCycleCallback,
              public SDK::Interface::ICustomMessageHandler
{
public:
    Model();

    /// The screen that receives model events. Exactly one is bound at a time.
    void bind(ModelListener* listener) { modelListener = listener; }

    // -- Where each screen was left -----------------------------------------------

    /// Where the lap list was opened from, so R2 and L2 go back there.
    enum class LapsFrom : uint8_t { Race, Summary, LastRace };

    struct UiState {
        uint8_t  homeSel     = 0;
        uint8_t  settingsSel = 0;
        uint8_t  newRaceSel  = 0;
        uint8_t  outSel      = 0;
        uint8_t  menuSel     = 0;
        LapsFrom lapsFrom    = LapsFrom::Race;
        uint8_t  holdFrom    = 0;      ///< ScreenId the hold goes back to if let go
        bool     countdownOff = false; ///< the runner put the countdown away: not again before the bell
        // Keep going on OUT, then R1 again by mistake, would finish the
        // unofficial lap at once: R1 on RUN does nothing for a moment after it.
        bool     keepGoingGuard = false;
        uint32_t keepGoingAt    = 0;   ///< lv_tick when Keep going was pressed
        bool     started     = false;  ///< the service's start-up message is in: moments can show
        bool     resumedDue  = false;  ///< "Race resumed" to show once started
        bool     outDue      = false;  ///< OUT to show once started
        // The race over by itself (race length): FINISHED, or OUT on the last
        // lap, shows while the service saves; then the summary.
        bool     waitSummary = false;  ///< FINISHED or the last lap's OUT is up: Ended does not switch screens
        bool     leaveForSummary = false; ///< ...and is done with: the summary as soon as it is in
        bool     summaryReady = false; ///< Ended came: the summary is in
        bool     summaryDue  = false;  ///< the summary to show once started
    };
    UiState& ui() { return mUi; }

    /// Remembered Run alerts menu positions.
    App::MenuNav::Nav& menu() { return mMenu; }

    // -- Controls ---------------------------------------------------------------------

    void handleKeyEvent(uint8_t key);
    void resetIdleTimer();
    /// A click (not a press or a release) of one of the four buttons.
    static bool isClickKey(uint8_t key);
    void exitApp();

    // -- What the screens read --------------------------------------------------------

    Race::View&       race() { return mRace; }
    const Race::View& race() const { return mRace; }

    bool            isUnitsImperial() const { return mRace.setup.imperial; }
    bool            is12HourFormat() const { return mTimeFormat12h; }
    const uint8_t*  getHrThresholds() const { return mHrThresholds; }
    uint8_t         getHrThresholdsCount() const { return mHrThresholdsCount; }
    const Settings& getSettings() const { return mSettings; }
    bool            hasGpsFix() const { return mGpsFix; }
    uint8_t         getAccessoryState() const { return mAccessoryState; }
    uint8_t         getBatteryLevel() const { return mBatteryLevel; }

    // -- Settings ------------------------------------------------------------------------

    void saveSettings(const Settings& sett);
    /// The race settings, after a change on the Settings screen.
    void saveRace(const Race::Setup& setup);

    void setRunAlertField(RunAlerts::Field field) { mRunAlertField = field; }
    RunAlerts::Field runAlertField() const { return mRunAlertField; }
    /// Store @p value in the field being edited (RunAlerts::setField()) and save.
    void saveRunAlert(uint32_t value);

    /// The last pace or heart-rate alert, for its pop-up.
    struct RunAlertInfo {
        Track::RunAlertKind kind  = Track::RunAlertKind::PACE_FAST;
        float               value = 0.0f;  ///< s/m for a pace, bpm for heart rate
    };
    const RunAlertInfo& getRunAlert() const { return mRunAlert; }

    // -- The race ---------------------------------------------------------------------------

    /// Start now, or at @p minuteOfDay (local).
    void startRace(bool now, uint16_t minuteOfDay = 0);
    void closeLap();
    void undo();
    void endRace(bool discard);
    /// "I'm still in" (after hold to confirm): the service counts the laps
    /// since OUT and answers with StillIn.
    void stillIn();
    /// FINISHED, or the last lap's OUT, is done with: on to the summary, as
    /// soon as the service has saved the race.
    void toSummary();
    /// The lap in progress is the race's last (race length).
    bool onLastLap() const { return mRace.live.lastLap != 0 && mRace.live.yard >= mRace.live.lastLap; }

    /// Where the race is: the waiting screen, the race face, or Home.
    ScreenId raceFace() const;
    /// Back to the race face (or Home) from a moment or a menu.
    void backToRace();
    /// The service's start-up message is in: on to where the race is.
    void onStarted();

    /// Open the lap list. From the race: THIS LAP in RUN, the newest lap in
    /// REST. After it: the newest lap.
    void openLaps(LapsFrom from);
    /// L1: an older lap. L2: a newer one, and past the newest back where
    /// the list was opened from.
    void lapOlder();
    void lapNewer();
    /// Where the lap list goes back to.
    void leaveLaps();

private:
    ModelListener*     modelListener;
    const SDK::Kernel& mKernel;

    // IGuiLifeCycleCallback
    void onStart() override;
    void onFrame() override;
    void onResume() override;
    void onSuspend() override;
    void onStop() override;

    // ICustomMessageHandler
    bool customMessageHandler(SDK::MessageBase* message) override;

    void onRaceUpdate(const CustomMessage::RaceUpdate& msg);
    void onRaceEvent(Race::Event event);
    /// The lap list page @p index: asked of the service, or THIS LAP.
    void showLap(uint16_t index);
    /// Moments wait while a hold is under way, or before the service's start-up message is in.
    bool momentsBlocked() const;
    void decIdleTimer();

    bool     mIsRunning = false;
    uint32_t mIdleTimer = 0;

    UiState           mUi {};
    App::MenuNav::Nav mMenu {};
    std::tm           mTime {};

    bool     mTimeFormat12h = false;
    uint8_t  mHrThresholds[App::Config::kHrThresholdsCount] = {};
    uint8_t  mHrThresholdsCount = App::Config::kHrThresholdsCount;
    Settings mSettings {};

    bool    mGpsFix         = false;
    uint8_t mBatteryLevel   = 0;
    uint8_t mAccessoryState = 0;   // SDK::Accessory::State (0 = UNAVAILABLE)

    RunAlerts::Field mRunAlertField = RunAlerts::Field::PaceFast;
    RunAlertInfo     mRunAlert {};

    Race::View mRace;
};

#endif // MODEL_HPP
