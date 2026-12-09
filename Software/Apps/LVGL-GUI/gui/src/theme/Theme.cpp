/**
 ******************************************************************************
 * @file    Theme.cpp
 * @brief   The Run app's fonts and BCKYRD's type scale (see Theme.hpp).
 ******************************************************************************
 */

#include "gui/theme/Theme.hpp"
#include "gui/Assets.hpp"

namespace Theme
{

const lv_font_t* font(Font f)
{
    switch (f) {
        case Font::Italic18:   return &poppins_italic_18;
        case Font::Italic20:   return &poppins_italic_20;
        case Font::Light60:    return &poppins_light_60;
        case Font::Medium18:   return &poppins_medium_18;
        case Font::Medium25:   return &poppins_medium_25;
        case Font::Medium40:   return &poppins_medium_40;
        case Font::Regular14:  return &poppins_regular_14;
        case Font::Regular16:  return &poppins_regular_16;
        case Font::Regular18:  return &poppins_regular_18;
        case Font::SemiBold20: return &poppins_semibold_20;
        case Font::SemiBold25: return &poppins_semibold_25;
        case Font::SemiBold30: return &poppins_semibold_30;
        case Font::SemiBold40: return &poppins_semibold_40;
        case Font::SemiBold60: return &poppins_semibold_60;
    }
    return &poppins_regular_18;
}

// -- The design system's text styles -----------------------------------------

const lv_font_t* font(Type t)
{
    switch (t) {
        case Type::Header:  return &poppins_regular_14;
        case Type::Caption: return &poppins_regular_16;
        case Type::Body:    return &poppins_medium_18;
        case Type::Choice:  return &poppins_semibold_20;
        case Type::Action:  return &poppins_semibold_25;
        case Type::Title:   return &poppins_semibold_30;
        case Type::Big:     return &poppins_semibold_40;
        case Type::Huge:    return &poppins_semibold_60;
    }
    return &poppins_medium_18;
}

const lv_font_t* fitFont(const char* text, int32_t maxWidth, std::initializer_list<const lv_font_t*> faces)
{
    const lv_font_t* last = nullptr;
    for (const lv_font_t* f : faces) {
        last = f;
        lv_point_t size;
        lv_text_get_size(&size, text, f, 0, 0, LV_COORD_MAX, LV_TEXT_FLAG_NONE);
        if (size.x <= maxWidth) {
            return f;
        }
    }
    return last != nullptr ? last : font(Type::Body);
}

void placeOnBaseline(lv_obj_t* label, const lv_font_t* f, int32_t baselineY)
{
    // base_line is the distance from the bottom of the line box up to the
    // baseline, so the box's top is the baseline less the rest of the line.
    lv_obj_set_y(label, baselineY - (lv_font_get_line_height(f) - f->base_line));
}

const lv_font_t* fitTitle(const char* text, int32_t maxWidth)
{
    return fitFont(text, maxWidth, { &poppins_semibold_30, &poppins_semibold_25, &poppins_semibold_20 });
}

} // namespace Theme
