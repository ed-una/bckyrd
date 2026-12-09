/**
 ******************************************************************************
 * @file    Widgets.hpp
 * @brief   The Run app's widgets, rebuilt from LVGL primitives.
 *
 * The widgets every UNA activity app shares (button hints, title, scroll
 * indicator, sensor row, battery, timer ring, toggle, wheel menu) come from
 * the SDK (SDK/GUI/LVGL/) and appear here under the Widgets namespace, with
 * Run's font and icons filled in. The rest are Run's own.
 *
 * Each class wraps the LVGL objects it creates on a parent and exposes the
 * same setters its TouchGFX container has. Geometry (positions, radii, arc
 * angles) is copied from the TouchGFX Designer output so the screens match.
 * Objects are owned by the LVGL parent; deleting the parent deletes them.
 * Classes that run an lv_timer stop it in their destructor.
 ******************************************************************************
 */

#ifndef WIDGETS_HPP
#define WIDGETS_HPP

#include <cstdint>
#include <ctime>
#include <memory>

#include "lvgl.h"

#include "SDK/GUI/LVGL/Battery.hpp"
#include "SDK/GUI/LVGL/Buttons.hpp"
#include "SDK/GUI/LVGL/ScrollIndicator.hpp"
#include "SDK/GUI/LVGL/SensorStatusRow.hpp"
#include "SDK/GUI/LVGL/TimerRing.hpp"
#include "SDK/GUI/LVGL/Title.hpp"
#include "SDK/GUI/LVGL/Toggle.hpp"
#include "gui/theme/Theme.hpp"

namespace Widgets
{

/// Screen centre, where every bezel arc is centred.
using SDK::LVGL::kCx;
using SDK::LVGL::kCy;

// The SDK's activity-app widgets, as they are.
using Buttons         = SDK::LVGL::Buttons;
using ScrollIndicator = SDK::LVGL::ScrollIndicator;
using Battery         = SDK::LVGL::Battery;
using TimerRing       = SDK::LVGL::TimerRing;
using Toggle          = SDK::LVGL::Toggle;

// -----------------------------------------------------------------------------
/// The SDK title in Run's Italic 18.
class Title : public SDK::LVGL::Title
{
public:
    Title(lv_obj_t* parent, const char* text)
        : SDK::LVGL::Title(parent, Theme::font(Theme::Font::Italic18), text)
    {
    }
};

// -----------------------------------------------------------------------------
/// The SDK sensor row with Run's GPS and heart icons.
class SensorStatusRow : public SDK::LVGL::SensorStatusRow
{
public:
    SensorStatusRow(lv_obj_t* parent, int32_t x, int32_t y, int32_t w, int32_t h);
};

// -----------------------------------------------------------------------------
/// Two-stage "two-tone" value picker (whole.fraction or minutes:seconds): the
/// component being edited is SemiBold 60 underlined in teal, the other Light 60, with the
/// next two values of the active component listed beneath it.
class TwoTonePicker
{
public:
    explicit TwoTonePicker(lv_obj_t* parent);

    void setTitle(const char* title);
    /// One centred teal subtitle (distance pickers).
    void renderSubtitleSingle(const char* label);
    /// Two subtitles, one over each column; the active one teal (time picker).
    /// @p insetLeft moves a wide left subtitle ("Min/km") clear of the L1 arc.
    void renderSubtitleDual(const char* left, const char* right, bool leftActive, bool insetLeft = false);
    /// The composite value plus the two upcoming values of the active component.
    void renderValue(bool leftActive, const char* left, const char* right, const char* sep,
                     const char* up1, const char* up2);

private:
    std::unique_ptr<Title>   mTitle;
    std::unique_ptr<Buttons> mButtons;
    lv_obj_t* mSubLeft  = nullptr;
    lv_obj_t* mSubRight = nullptr;
    lv_obj_t* mValLeft  = nullptr;
    lv_obj_t* mValSep   = nullptr;
    lv_obj_t* mValRight = nullptr;
    lv_obj_t* mNext1    = nullptr;
    lv_obj_t* mNext2    = nullptr;
    lv_obj_t* mUnderline = nullptr;   ///< teal, under the part being edited
};

} // namespace Widgets

#endif // WIDGETS_HPP
