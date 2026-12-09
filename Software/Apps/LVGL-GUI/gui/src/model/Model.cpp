/**
 ******************************************************************************
 * @file    Model.cpp
 * @brief   The screens' side of BCKYRD (see Model.hpp).
 ******************************************************************************
 */

#include "gui/model/Model.hpp"
#include "gui/model/ModelListener.hpp"

#include <cstring>

#define LOG_MODULE_PRX      "Model"
#define LOG_MODULE_LEVEL    LOG_LEVEL_INFO
#include "SDK/UnaLogger/Logger.h"

#include "SDK/Kernel/KernelProviderGUI.hpp"
#include "SDK/Messages/MessageGuard.hpp"
#include "SDK/Port/LVGL/LvglPort.hpp"

#include "gui/screens/ScreenManager.hpp"

namespace
{
ScreenManager& screens()
{
    return ScreenManager::instance();
}
} // namespace

Model::Model()
    : modelListener(nullptr)
    , mKernel(SDK::KernelProviderGUI::GetInstance().getKernel())
{
    SDK::LVGL::Port::GetInstance().setAppLifeCycleCallback(this);
    SDK::LVGL::Port::GetInstance().setCustomMessageHandler(this);
    std::memcpy(mHrThresholds, CustomMessage::kHrThresholdsDefault, sizeof(mHrThresholds));
    mRace.setup = mSettings.race;
}

// =============================================================================
// Controls
// =============================================================================

void Model::handleKeyEvent(uint8_t key)
{
    if (isClickKey(key)) {
        resetIdleTimer();
    }
}

void Model::resetIdleTimer()
{
    mIdleTimer = App::Config::kScreenTimeoutSteps;
}

void Model::exitApp()
{
    LOG_INFO("Leaving the app\n");
    SDK::LVGL::Port::GetInstance().setAppLifeCycleCallback(nullptr);
    SDK::LVGL::Port::GetInstance().setCustomMessageHandler(nullptr);
    mKernel.sys.exit();
}

// =============================================================================
// Settings
// =============================================================================

void Model::saveSettings(const Settings& sett)
{
    mSettings   = sett;
    mRace.setup = sett.race;
    SDK::send_msg<CustomMessage::SettingsSave>(mKernel, mSettings);
}

void Model::saveRace(const Race::Setup& setup)
{
    Settings sett = mSettings;
    sett.race     = setup;
    saveSettings(sett);
}

void Model::saveRunAlert(uint32_t value)
{
    Settings sett = mSettings;
    RunAlerts::setField(mRunAlertField, value, isUnitsImperial(), sett.runAlerts);
    saveSettings(sett);
}

// =============================================================================
// The race
// =============================================================================

void Model::startRace(bool now, uint16_t minuteOfDay)
{
    LOG_INFO("Start race: %s %u\n", now ? "now" : "at", static_cast<unsigned>(minuteOfDay));
    mUi.countdownOff = false;
    mUi.outSel       = 0;
    mUi.menuSel      = 0;
    mUi.waitSummary  = false;
    mUi.leaveForSummary = false;
    mUi.summaryReady = false;
    mUi.summaryDue   = false;
    SDK::send_msg<CustomMessage::RaceStart>(mKernel, now, minuteOfDay);
}

void Model::closeLap()
{
    SDK::send_msg<CustomMessage::RaceCloseLap>(mKernel);
}

void Model::undo()
{
    SDK::send_msg<CustomMessage::RaceUndo>(mKernel);
}

void Model::endRace(bool discard)
{
    LOG_INFO("End race: %s\n", discard ? "discard" : "save");
    if (!mRace.active && mUi.waitSummary) {
        // The last lap's OUT: the race is over and saved already.
        toSummary();
        return;
    }
    SDK::send_msg<CustomMessage::RaceEnd>(mKernel, discard);
}

void Model::stillIn()
{
    LOG_INFO("I'm still in\n");
    SDK::send_msg<CustomMessage::RaceStillIn>(mKernel);
}

void Model::toSummary()
{
    mUi.leaveForSummary = true;
    if (mUi.summaryReady) {
        mUi.waitSummary     = false;
        mUi.leaveForSummary = false;
        screens().goTo(ScreenId::Summary);
    }
}

ScreenId Model::raceFace() const
{
    if (!mRace.active) {
        return ScreenId::Home;
    }
    return mRace.live.phase == Race::Phase::Waiting ? ScreenId::Waiting : ScreenId::Race;
}

void Model::backToRace()
{
    screens().goTo(raceFace());
}

void Model::onStarted()
{
    mUi.started = true;
    if (mUi.summaryDue) {
        // The race ended (race length) while the watch was off.
        mUi.summaryDue = false;
        mUi.outDue     = false;
        mUi.resumedDue = false;
        screens().goTo(ScreenId::Summary);
    } else if (mRace.active && mUi.outDue) {
        mUi.outDue     = false;
        mUi.resumedDue = false;
        screens().goTo(ScreenId::Out);
    } else if (mRace.active && mUi.resumedDue) {
        mUi.resumedDue = false;
        screens().goTo(ScreenId::Resumed);
    } else if (mRace.active) {
        backToRace();
    }
    // No race: Home stays, or wherever the runner has already gone.
}

bool Model::momentsBlocked() const
{
    const ScreenId cur = screens().current();
    return !mUi.started || cur == ScreenId::HoldEnd || cur == ScreenId::HoldDiscard
           || cur == ScreenId::HoldStillIn;
}

// -- The lap list ------------------------------------------------------------------

void Model::openLaps(LapsFrom from)
{
    mUi.lapsFrom = from;
    if (from == LapsFrom::Race) {
        if (!mRace.active || mRace.live.yard == 0) {
            return;
        }
        // The lap in progress is the newest page: THIS LAP in RUN, the lap
        // just finished in REST.
        mRace.lapCount = static_cast<uint16_t>(mRace.live.lapsKept + 1);
        showLap(mRace.live.lapsKept);
    } else {
        if (mRace.lastLaps == 0) {
            return;
        }
        mRace.lapCount = mRace.lastLaps;
        showLap(static_cast<uint16_t>(mRace.lastLaps - 1));
    }
}

void Model::showLap(uint16_t index)
{
    mRace.lapIndex = index;
    mRace.thisLap  = mUi.lapsFrom == LapsFrom::Race && index == mRace.live.lapsKept
                     && mRace.live.phase == Race::Phase::Run;
    if (!mRace.thisLap) {
        SDK::send_msg<CustomMessage::LapPageRequest>(mKernel, index);
    }
    screens().goTo(ScreenId::Lap);
}

void Model::lapOlder()
{
    if (mRace.lapIndex > 0) {
        showLap(static_cast<uint16_t>(mRace.lapIndex - 1));
    }
}

void Model::lapNewer()
{
    if (mRace.lapIndex + 1u < mRace.lapCount) {
        showLap(static_cast<uint16_t>(mRace.lapIndex + 1));
    } else {
        leaveLaps();
    }
}

void Model::leaveLaps()
{
    switch (mUi.lapsFrom) {
        case LapsFrom::Summary:  screens().goTo(ScreenId::Summary); break;
        case LapsFrom::LastRace: screens().goTo(ScreenId::LastRace); break;
        case LapsFrom::Race:
        default:                 backToRace(); break;
    }
}

// =============================================================================
// Messages from the service
// =============================================================================

void Model::onRaceUpdate(const CustomMessage::RaceUpdate& msg)
{
    const bool wasActive = mRace.active;
    mRace.live   = msg.live;
    mRace.active = msg.active;

    const Race::Event event = static_cast<Race::Event>(msg.event);
    if (event != Race::Event::None) {
        LOG_INFO("Race event %u, lap %u\n", static_cast<unsigned>(event), static_cast<unsigned>(msg.live.yard));
        onRaceEvent(event);
        return;
    }

    // The last message of the service's start-up burst (Service::onStartGUI).
    if (!mUi.started) {
        onStarted();
        return;
    }

    const ScreenId cur = screens().current();
    // A race ended elsewhere (the service restarted without one): leave the race screens.
    if (wasActive && !mRace.active && (cur == ScreenId::Race || cur == ScreenId::Waiting)) {
        screens().goTo(ScreenId::Home);
        return;
    }
    // The race came in after the start had already left Home showing.
    if (!wasActive && mRace.active && cur == ScreenId::Home) {
        backToRace();
        return;
    }
    // The live lap page follows the race.
    if (cur == ScreenId::Lap && mUi.lapsFrom == LapsFrom::Race && mRace.lapIndex == mRace.live.lapsKept
        && !mRace.thisLap) {
        SDK::send_msg<CustomMessage::LapPageRequest>(mKernel, mRace.lapIndex);
    }
    if (modelListener) {
        modelListener->onRaceUpdate();
    }
}

void Model::onRaceEvent(Race::Event event)
{
    const ScreenId cur = screens().current();
    switch (event) {
        case Race::Event::Started:
            if (mUi.started) {
                backToRace();   // waiting for a timed start, or GO follows at once
            }
            break;

        case Race::Event::FiveMin:
        case Race::Event::OneMin:
            if (!momentsBlocked()) {
                screens().goTo(event == Race::Event::FiveMin ? ScreenId::FiveMin : ScreenId::OneMin);
            }
            break;

        case Race::Event::Countdown:
            if (!momentsBlocked() && !mUi.countdownOff) {
                screens().goTo(ScreenId::Countdown);   // builds it again with the new second
            } else if (modelListener) {
                modelListener->onRaceUpdate();
            }
            break;

        case Race::Event::Go:
            mUi.countdownOff = false;
            if (!momentsBlocked()) {
                screens().goTo(ScreenId::Go);
            }
            break;

        case Race::Event::LapDone:
            if (!momentsBlocked()) {
                screens().goTo(ScreenId::LapDone);
            }
            break;

        case Race::Event::Undone:
            if (!momentsBlocked()) {
                screens().goTo(ScreenId::Race);
            }
            break;

        case Race::Event::Out:
            mUi.outSel = 0;
            if (!mRace.active) {
                // The end bell caught the last lap: the race is over, and
                // being saved. OUT with End race only, then the summary.
                mUi.outSel          = 1;
                mUi.waitSummary     = true;
                mUi.leaveForSummary = false;
                mUi.summaryReady    = false;
            }
            if (!mUi.started) {
                mUi.outDue = true;
            } else if (cur != ScreenId::HoldEnd && cur != ScreenId::HoldDiscard && cur != ScreenId::HoldStillIn) {
                screens().goTo(ScreenId::Out);
            }
            break;

        case Race::Event::Charge:
        case Race::Event::ChargeNow:
            if (!momentsBlocked()) {
                screens().goTo(event == Race::Event::Charge ? ScreenId::Charge : ScreenId::ChargeNow);
            }
            break;

        case Race::Event::StillIn:
            // Official again: the pill reads LAP n once more.
            mUi.outSel = 0;
            if (mUi.started) {
                backToRace();
            }
            break;

        case Race::Event::Resumed:
            if (!mUi.started) {
                mUi.resumedDue = true;
            } else {
                screens().goTo(ScreenId::Resumed);
            }
            break;

        case Race::Event::Finished:
            // The last lap done and its Undo over: FINISHED while the race is saved.
            mUi.waitSummary     = true;
            mUi.leaveForSummary = false;
            mUi.summaryReady    = false;
            if (mUi.started) {
                screens().goTo(ScreenId::Finished);
            }
            break;

        case Race::Event::Ended:
            mUi.summaryReady = true;
            if (!mUi.started) {
                mUi.summaryDue = true;
            } else if (!mUi.waitSummary || mUi.leaveForSummary) {
                mUi.waitSummary     = false;
                mUi.leaveForSummary = false;
                screens().goTo(ScreenId::Summary);
            }
            break;

        case Race::Event::Discarded:
            mUi.homeSel = 0;
            screens().goTo(ScreenId::Home);
            break;

        case Race::Event::None:
        default:
            break;
    }
}

bool Model::customMessageHandler(SDK::MessageBase* msg)
{
    switch (msg->getType()) {
        case CustomMessage::LOCAL_TIME: {
            auto* m = static_cast<CustomMessage::Time*>(msg);
            mTime = m->localTime;
            const uint16_t now = static_cast<uint16_t>(mTime.tm_hour * 60 + mTime.tm_min);
            mRace.nextStartMin = static_cast<uint16_t>(((now / 60u) + 1u) % 24u * 60u);
        } break;

        case CustomMessage::BATTERY:
            mBatteryLevel = static_cast<CustomMessage::Battery*>(msg)->level;
#ifndef BCKYRD_DESIGN_GALLERY
            mRace.battery = mBatteryLevel;   // drawn with the next race update
#endif
            break;

        case CustomMessage::GPS_FIX:
            mGpsFix = static_cast<CustomMessage::GpsFix*>(msg)->state;
            if (modelListener) {
                modelListener->onGpsFix(mGpsFix);
            }
            break;

        case CustomMessage::SETTINGS_UPDATE: {
            auto* m = static_cast<CustomMessage::SettingsUpd*>(msg);
            mSettings      = m->settings;
            mTimeFormat12h = m->timeFormat12h;
            std::memcpy(mHrThresholds, m->hrThresholds, sizeof(mHrThresholds));
            mHrThresholdsCount = m->hrThresholdsCount;
#ifndef BCKYRD_DESIGN_GALLERY
            mRace.setup     = mSettings.race;
            mRace.live.h12  = mTimeFormat12h;
#endif
            if (modelListener) {
                modelListener->onSettings(mSettings);
            }
        } break;

        case CustomMessage::ACCESSORY_STATUS: {
            auto* m = static_cast<CustomMessage::AccessoryStatusUpd*>(msg);
            mAccessoryState = m->state;
            if (modelListener) {
                modelListener->onAccessoryStatus(m->state, m->name);
            }
        } break;

        case CustomMessage::RUN_ALERT: {
            auto* m = static_cast<CustomMessage::RunAlert*>(msg);
            mRunAlert.kind  = static_cast<Track::RunAlertKind>(m->kind);
            mRunAlert.value = m->value;
#ifndef BCKYRD_DESIGN_GALLERY
            const ScreenId cur = screens().current();
            if (cur == ScreenId::RunAlert) {
                if (modelListener) {
                    modelListener->onRunAlert();
                }
            } else if (cur == ScreenId::Race) {
                screens().goTo(ScreenId::RunAlert);
            }
#endif
        } break;

#ifndef BCKYRD_DESIGN_GALLERY
        // The gallery shows its own sample race: the service's is left out.
        case CustomMessage::RACE_UPDATE:
            onRaceUpdate(*static_cast<CustomMessage::RaceUpdate*>(msg));
            break;

        case CustomMessage::RACE_SUMMARY: {
            auto* m = static_cast<CustomMessage::RaceSummary*>(msg);
            mRace.summary     = m->summary;
            mRace.lastRace    = m->lastRace;
            mRace.hasLastRace = m->hasLastRace;
            mRace.lastLaps    = m->lastLaps;
            if (modelListener) {
                modelListener->onRaceUpdate();
            }
        } break;

        case CustomMessage::LAP_PAGE: {
            auto* m = static_cast<CustomMessage::LapPage*>(msg);
            if (m->index == mRace.lapIndex && !mRace.thisLap) {
                mRace.lap      = m->yard;
                mRace.lapCount = m->count;
                if (modelListener) {
                    modelListener->onLapPage();
                }
            }
        } break;
#endif

        default:
            break;
    }
    return true;
}

// =============================================================================
// Lifecycle
// =============================================================================

void Model::decIdleTimer()
{
    if (mIdleTimer > 0) {
        if (--mIdleTimer == 0 && modelListener) {
            modelListener->onIdleTimeout();
        }
    }
}

bool Model::isClickKey(uint8_t key)
{
    return key == SDK::GUI::Button::L1 || key == SDK::GUI::Button::L2 || key == SDK::GUI::Button::R1
           || key == SDK::GUI::Button::R2;
}

void Model::onStart()
{
    LOG_INFO("Started\n");
}

void Model::onFrame()
{
    if (mIsRunning) {
        decIdleTimer();
    }
}

void Model::onResume()
{
    mIsRunning = true;
    resetIdleTimer();
}

void Model::onSuspend()
{
    mIsRunning = false;
    if (modelListener) {
        modelListener->onSuspend();
    }
}

void Model::onStop()
{
    LOG_INFO("Stopped by the system\n");
}
