/**
 ******************************************************************************
 * @file    RaceUi.hpp
 * @brief   BCKYRD's own components: text in the type scale, the coloured
 *          pill, the yard ring and the race wheel menu.
 *
 * Built from LVGL primitives and the SDK's drawing helpers, in the design
 * system of Theme.hpp: all text white, or black on a filled colour; greys
 * for shapes only.
 ******************************************************************************
 */

#ifndef RACE_UI_HPP
#define RACE_UI_HPP

#include <cstdint>

#include "lvgl.h"
#include "SDK/GUI/LVGL/WheelMenu.hpp"
#include "gui/theme/Theme.hpp"
#include "gui/race/RaceView.hpp"

namespace RaceUi
{

/// A label in one of the type scale's faces, its box top at @p y.
lv_obj_t* text(lv_obj_t* parent, Theme::Type t, const char* s, int32_t x, int32_t y, int32_t w,
               lv_text_align_t align = LV_TEXT_ALIGN_CENTER,
               uint32_t colour = Theme::Palette::kText);

/// A label placed so its baseline is at @p baseline. Use this for numbers,
/// so values in different faces line up.
lv_obj_t* textOnBaseline(lv_obj_t* parent, Theme::Type t, const char* s, int32_t x,
                         int32_t baseline, int32_t w,
                         lv_text_align_t align = LV_TEXT_ALIGN_CENTER,
                         uint32_t colour = Theme::Palette::kText);

/// A grid cell centred on @p cx: a small capital label (Header face) at
/// @p labelY, and the value in @p face on @p baseline.
void cell(lv_obj_t* parent, int32_t cx, int32_t w, int32_t labelY, const char* label,
          Theme::Type face, int32_t baseline, const char* value);

/// Fill the whole screen with @p colour (the full-screen moments).
void fillScreen(lv_obj_t* root, uint32_t colour);

/// The colour of the phase: lime RUN, blue REST, red OUT.
uint32_t phaseColour(Race::Phase phase);

/// The ring's colour for the time left: amber in the last minute, red in
/// the last 10 s, else @p normal.
uint32_t warnColour(uint32_t secLeft, uint32_t normal);

// -----------------------------------------------------------------------------
/// A filled, rounded label: black text on a colour (the yard pill, the
/// status pill, the undo pill).
class Pill
{
public:
    /// @p textColour: black, except white on a black pill (on a coloured screen).
    Pill(lv_obj_t* parent, int32_t x, int32_t y, int32_t w, int32_t h, uint32_t fill,
         const char* text, Theme::Type face = Theme::Type::Choice,
         uint32_t textColour = Theme::Palette::kOnColour);
    lv_obj_t* box() const { return mBox; }
    void setText(const char* text);
    void setFill(uint32_t fill);

private:
    lv_obj_t* mBox   = nullptr;
    lv_obj_t* mLabel = nullptr;
};

// -----------------------------------------------------------------------------
/// The yard as a clock on the bezel: a thin ring inside the button hint arcs.
/// From 12 o'clock, clockwise, the yard's time since the bell. In RUN the
/// arc grows in lime; once the yard is closed the run part stays lime, the
/// rest part grows in blue, and a white tick marks the close. The growing
/// part turns amber in the last minute and red in the last 10 s.
class YardRing
{
public:
    static constexpr int32_t kRadius = 104;   ///< centre line; the hint arcs are at 113
    static constexpr int32_t kWidth  = 6;

    explicit YardRing(lv_obj_t* parent);
    /// @p yardSec: the yard time. @p runSec: RUN, time since the bell; REST,
    /// the close time. @p secLeft: to the next bell.
    void set(Race::Phase phase, uint32_t yardSec, uint32_t runSec, uint32_t secLeft);

private:
    lv_obj_t*          mTrack = nullptr;
    lv_obj_t*          mRun   = nullptr;
    lv_obj_t*          mRest  = nullptr;
    lv_obj_t*          mTick  = nullptr;
    lv_point_precise_t mTickPts[2] {};
};

// -----------------------------------------------------------------------------
/// The SDK wheel menu in BCKYRD's faces: Title for the selected item, Body
/// for the next, Body for a selected item's hint line (a setting's value).
/// The lens is RunLVGL's dark teal, so amber stays for warnings.
class Wheel : public SDK::LVGL::WheelMenu
{
public:
    Wheel(lv_obj_t* parent, const Item* items, uint16_t count);
};

} // namespace RaceUi

#endif // RACE_UI_HPP
