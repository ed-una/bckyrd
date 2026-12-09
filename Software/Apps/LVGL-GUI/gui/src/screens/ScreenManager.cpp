/**
 ******************************************************************************
 * @file    ScreenManager.cpp
 * @brief   Owns the active screen and switches between them.
 ******************************************************************************
 */

#include "gui/screens/ScreenManager.hpp"

#include "lvgl.h"

#define LOG_MODULE_PRX      "ScreenManager"
#define LOG_MODULE_LEVEL    LOG_LEVEL_INFO
#include "SDK/UnaLogger/Logger.h"

#include "gui/model/Model.hpp"
#include "gui/screens/Screen.hpp"
#include "gui/screens/RaceScreens.hpp"
#include "gui/screens/MenuRunAlertsScreen.hpp"
#include "gui/screens/MenuRunLimitsScreen.hpp"
#include "gui/screens/MenuRunPaceLimitScreen.hpp"
#include "gui/screens/RunAlertPickerScreen.hpp"
#include "gui/screens/MenuRunHrListScreen.hpp"
#include "gui/screens/RunAlertSavedScreen.hpp"
#include "gui/screens/TrackRunAlertScreen.hpp"
#include "gui/gallery/Gallery.hpp"

ScreenManager& ScreenManager::instance()
{
    static ScreenManager sInstance;
    return sInstance;
}

void ScreenManager::start(Model& model, ScreenId first)
{
    mModel = &model;
    switchNow(first);
}

bool ScreenManager::goTo(ScreenId id)
{
    mPending = id;
    if (!mPendingSet) {
        if (lv_async_call(&ScreenManager::asyncCb, this) != LV_RESULT_OK) {
            // LVGL's pool had no room for the request. Leave the flag clear
            // so the next goTo() tries again.
            LOG_ERROR("Switch to screen %u could not be scheduled\n", static_cast<unsigned>(id));
            return false;
        }
        mPendingSet = true;
    }
    return true;
}

bool ScreenManager::refresh()
{
    return goTo(current());
}

void ScreenManager::asyncCb(void* user)
{
    auto* self = static_cast<ScreenManager*>(user);
    self->mPendingSet = false;
    self->switchNow(self->mPending);
}

void ScreenManager::switchNow(ScreenId id)
{
    Screen* next = create(id);
    if (!next) {
        LOG_WARNING("No screen for id %u\n", static_cast<unsigned>(id));
        return;
    }

    Screen* old = mCurrent;
    if (old) {
        old->onHide();
        mModel->bind(nullptr);
    }

    // Build and show the new screen, then free the old one. Both widget
    // trees exist for the duration of the switch, so the pool must hold the
    // largest such pair.
    next->create();
    lv_screen_load(next->root());
    mCurrent   = next;
    const bool same = id == mCurrentId;
    mCurrentId = id;

    if (old) {
        delete old;
    }

    mModel->bind(next);
    mRebuilt = same;
    next->onShow();
    mRebuilt = false;

    // The pool's peak, on a real switch (not the once-a-second rebuild).
    if (!same) {
        lv_mem_monitor_t mon;
        lv_mem_monitor(&mon);
        LOG_INFO("Screen %u. LVGL pool: %u/%u B used, peak %u%%\n", static_cast<unsigned>(id),
                 static_cast<unsigned>(mon.total_size - mon.free_size), static_cast<unsigned>(mon.total_size),
                 static_cast<unsigned>(mon.max_used) * 100u / static_cast<unsigned>(mon.total_size));
    }
}

Screen* ScreenManager::create(ScreenId id)
{
    Model&          m  = *mModel;
    Model::UiState& ui = m.ui();

    switch (id) {
        case ScreenId::Home:               return new HomeScreen(m, ui.homeSel);
        case ScreenId::Settings:           return new SettingsScreen(m, ui.settingsSel);
        case ScreenId::NewRace:            return new NewRaceScreen(m, ui.newRaceSel);
        case ScreenId::StartTime:          return new StartTimeScreen(m);
        case ScreenId::Waiting:            return new WaitingScreen(m);
        case ScreenId::Race:               return new RaceScreen(m);
        case ScreenId::Lap:                return new LapScreen(m);
        case ScreenId::FiveMin:            return new MomentScreen(m, MomentScreen::Kind::FiveMin);
        case ScreenId::OneMin:             return new MomentScreen(m, MomentScreen::Kind::OneMin);
        case ScreenId::Countdown:          return new MomentScreen(m, MomentScreen::Kind::Countdown);
        case ScreenId::Go:                 return new MomentScreen(m, MomentScreen::Kind::Go);
        case ScreenId::LapDone:            return new MomentScreen(m, MomentScreen::Kind::LapDone);
        case ScreenId::Resumed:            return new MomentScreen(m, MomentScreen::Kind::Resumed);
        case ScreenId::Finished:           return new MomentScreen(m, MomentScreen::Kind::Finished);
        case ScreenId::Charge:             return new MomentScreen(m, MomentScreen::Kind::Charge);
        case ScreenId::ChargeNow:          return new MomentScreen(m, MomentScreen::Kind::ChargeNow);
        case ScreenId::Out:                return new OutScreen(m, ui.outSel);
        case ScreenId::RaceMenu:           return new RaceMenuScreen(m, ui.menuSel);
        case ScreenId::HoldEnd:            return new HoldScreen(m, HoldScreen::Action::End);
        case ScreenId::HoldDiscard:        return new HoldScreen(m, HoldScreen::Action::Discard);
        case ScreenId::HoldStillIn:        return new HoldScreen(m, HoldScreen::Action::StillIn);
        case ScreenId::Summary:            return new SummaryScreen(m, false);
        case ScreenId::LastRace:           return new SummaryScreen(m, true);

        case ScreenId::MenuRunAlerts:      return new MenuRunAlertsScreen(m);
        case ScreenId::MenuRunPace:        return new MenuRunLimitsScreen(m, MenuRunLimitsScreen::Kind::Pace);
        case ScreenId::MenuRunHr:          return new MenuRunLimitsScreen(m, MenuRunLimitsScreen::Kind::HeartRate);
        case ScreenId::MenuRunPaceLimit:   return new MenuRunPaceLimitScreen(m);
        case ScreenId::MenuRunAlertPicker: return new RunAlertPickerScreen(m);
        case ScreenId::MenuRunHrList:      return new MenuRunHrListScreen(m);
        case ScreenId::MenuRunAlertSaved:  return new RunAlertSavedScreen(m);
        case ScreenId::RunAlert:           return new TrackRunAlertScreen(m);

#ifdef BCKYRD_DESIGN_GALLERY
        case ScreenId::Gallery:            return Gallery::make(m);
#else
        case ScreenId::Gallery:            break;   // not in a race build: keeps the gallery's code out
#endif
    }
    return nullptr;
}
