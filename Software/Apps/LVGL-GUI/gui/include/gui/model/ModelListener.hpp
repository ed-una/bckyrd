/**
 ******************************************************************************
 * @file    ModelListener.hpp
 * @brief   Events the Model raises towards the active screen.
 *
 * The Model binds exactly one listener (the screen on display) and calls
 * these as service messages arrive. onSuspend() lets a screen with a hold in
 * progress cancel it, since no button release can reach it while the GUI is
 * off screen.
 ******************************************************************************
 */

#ifndef MODELLISTENER_HPP
#define MODELLISTENER_HPP

#include <cstdint>

#include "Settings.hpp"
#include "gui/model/Model.hpp"

class ModelListener
{
public:
    ModelListener() : model(nullptr) {}
    virtual ~ModelListener() = default;

    void bind(Model* m) { model = m; }

    virtual void onIdleTimeout() {}
    virtual void onSuspend() {}
    virtual void onGpsFix(bool acquired) { (void)acquired; }
    virtual void onSettings(const Settings& settings) { (void)settings; }
    virtual void onAccessoryStatus(uint8_t state, const char* name) { (void)state; (void)name; }
    /// A pace or heart-rate alert played (Model::getRunAlert()).
    virtual void onRunAlert() {}
    /// The race moved on a second (no event): screens that show it live
    /// build themselves again.
    virtual void onRaceUpdate() {}
    /// The lap list page asked for has come (Model::race().lap).
    virtual void onLapPage() {}

protected:
    Model* model;
};

#endif // MODELLISTENER_HPP
