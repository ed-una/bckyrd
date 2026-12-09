/**
 ******************************************************************************
 * @file    Widgets.cpp
 * @brief   The Run app's own widgets, rebuilt from LVGL primitives.
 ******************************************************************************
 */

#include "gui/widgets/Widgets.hpp"

#include <cmath>
#include "gui/Assets.hpp"

#include <cstdio>

using namespace SDK::GUI;

namespace Widgets
{

// --- SensorStatusRow ---------------------------------------------------------

SensorStatusRow::SensorStatusRow(lv_obj_t* parent, int32_t x, int32_t y, int32_t w, int32_t h)
    : SDK::LVGL::SensorStatusRow(parent, x, y, w, h, &img_sensorgpslight, &img_sensorhrlight)
{
}

// --- TwoTonePicker ---------------------------------------------------------

namespace
{
// BCKYRD: all text white. The part being edited is SemiBold with a teal
// line under it, the other Light, and the next values are listed under the
// part being edited.
constexpr uint32_t kPickerActive   = Color::WHITE;
constexpr uint32_t kPickerInactive = Color::WHITE;
} // namespace

TwoTonePicker::TwoTonePicker(lv_obj_t* parent)
{
    using F = Theme::Font;
    mButtons = std::make_unique<Buttons>(parent);
    // Fixed bezel mapping: left = scroll, R1 = confirm/advance, R2 = skip/back.
    mButtons->set(Buttons::WHITE, Buttons::WHITE, Buttons::AMBER, Buttons::WHITE);

    mSubLeft  = Theme::label(parent, F::Italic20, "", 5, 58, 110, LV_TEXT_ALIGN_CENTER, kPickerActive);
    mSubRight = Theme::label(parent, F::Italic20, "", 127, 58, 108, LV_TEXT_ALIGN_CENTER, kPickerInactive);
    mValLeft  = Theme::label(parent, F::SemiBold60, "", 5, 92, 110, LV_TEXT_ALIGN_RIGHT, kPickerActive);
    mValSep   = Theme::label(parent, F::Light60, "", 110, 92, 22, LV_TEXT_ALIGN_CENTER, kPickerInactive);
    mValRight = Theme::label(parent, F::Light60, "", 127, 92, 108, LV_TEXT_ALIGN_LEFT, kPickerInactive);
    mNext1    = Theme::label(parent, F::Medium40, "", 5, 151, 110, LV_TEXT_ALIGN_RIGHT, kPickerInactive);
    mNext2    = Theme::label(parent, F::Medium25, "", 5, 193, 110, LV_TEXT_ALIGN_RIGHT, kPickerInactive);
    mTitle    = std::make_unique<Title>(parent, "");
    mUnderline = Theme::box(parent, 0, 0, 0, 3, Theme::Palette::kDoneTeal, 1);
}

void TwoTonePicker::setTitle(const char* title)
{
    mTitle->setText(title);
}

void TwoTonePicker::renderSubtitleSingle(const char* label)
{
    lv_obj_set_pos(mSubLeft, 20, 58);
    lv_obj_set_width(mSubLeft, 200);
    lv_label_set_text(mSubLeft, label);
    lv_obj_set_style_text_color(mSubLeft, Theme::rgb(kPickerActive), LV_PART_MAIN);
    lv_label_set_text(mSubRight, "");
}

void TwoTonePicker::renderSubtitleDual(const char* left, const char* right, bool leftActive, bool insetLeft)
{
    // Inset: centred on x 73, so a wide "Min/km" starts no further left than
    // "Mins." does and keeps clear of the L1 arc.
    lv_obj_set_pos(mSubLeft, insetLeft ? 31 : 5, 58);
    lv_obj_set_width(mSubLeft, insetLeft ? 84 : 110);
    lv_label_set_text(mSubLeft, left);
    lv_obj_set_style_text_color(mSubLeft, Theme::rgb(leftActive ? kPickerActive : kPickerInactive), LV_PART_MAIN);
    lv_label_set_text(mSubRight, right);
    lv_obj_set_style_text_color(mSubRight, Theme::rgb(leftActive ? kPickerInactive : kPickerActive), LV_PART_MAIN);
}

void TwoTonePicker::renderValue(bool leftActive, const char* left, const char* right, const char* sep,
                                const char* up1, const char* up2)
{
    lv_label_set_text(mValSep, sep);

    const auto leftFont  = Theme::font(leftActive ? Theme::Font::SemiBold60 : Theme::Font::Light60);
    const auto rightFont = Theme::font(leftActive ? Theme::Font::Light60 : Theme::Font::SemiBold60);

    lv_label_set_text(mValLeft, left);
    lv_obj_set_style_text_font(mValLeft, leftFont, LV_PART_MAIN);
    lv_obj_set_style_text_color(mValLeft, Theme::rgb(leftActive ? kPickerActive : kPickerInactive), LV_PART_MAIN);

    lv_label_set_text(mValRight, right);
    lv_obj_set_style_text_font(mValRight, rightFont, LV_PART_MAIN);
    lv_obj_set_style_text_color(mValRight, Theme::rgb(leftActive ? kPickerInactive : kPickerActive), LV_PART_MAIN);

    // Upcoming values sit under the active component, pulled towards the centre.
    if (leftActive) {
        lv_obj_set_pos(mNext1, 5, 151);
        lv_obj_set_width(mNext1, 110);
        lv_obj_set_pos(mNext2, 5, 193);
        lv_obj_set_width(mNext2, 110);
        lv_obj_set_style_text_align(mNext1, LV_TEXT_ALIGN_RIGHT, LV_PART_MAIN);
        lv_obj_set_style_text_align(mNext2, LV_TEXT_ALIGN_RIGHT, LV_PART_MAIN);
    } else {
        lv_obj_set_pos(mNext1, 127, 151);
        lv_obj_set_width(mNext1, 108);
        lv_obj_set_pos(mNext2, 127, 193);
        lv_obj_set_width(mNext2, 108);
        lv_obj_set_style_text_align(mNext1, LV_TEXT_ALIGN_LEFT, LV_PART_MAIN);
        lv_obj_set_style_text_align(mNext2, LV_TEXT_ALIGN_LEFT, LV_PART_MAIN);
    }
    lv_label_set_text(mNext1, up1 ? up1 : "");
    lv_label_set_text(mNext2, up2 ? up2 : "");

    // The teal line under the part being edited, as wide as its text, a few
    // pixels below the baseline.
    const char* active = leftActive ? left : right;
    const lv_font_t* f = Theme::font(Theme::Font::SemiBold60);
    lv_point_t sz;
    lv_text_get_size(&sz, active, f, 0, 0, LV_COORD_MAX, LV_TEXT_FLAG_NONE);
    const int32_t w = sz.x > 110 ? 110 : sz.x;
    const int32_t baseline = 92 + lv_font_get_line_height(f) - f->base_line;
    const int32_t x = leftActive ? 115 - w : 127;
    lv_obj_set_pos(mUnderline, x, baseline + 4);
    lv_obj_set_size(mUnderline, w, 3);
}

} // namespace Widgets
