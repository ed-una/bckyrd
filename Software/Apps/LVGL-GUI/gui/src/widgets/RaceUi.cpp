/**
 ******************************************************************************
 * @file    RaceUi.cpp
 * @brief   BCKYRD's own components (see the header).
 ******************************************************************************
 */

#include "gui/widgets/RaceUi.hpp"

#include <cmath>

#include "gui/Assets.hpp"
#include "gui/model/Model.hpp"

namespace RaceUi
{
namespace P = Theme::Palette;

lv_obj_t* text(lv_obj_t* parent, Theme::Type t, const char* s, int32_t x, int32_t y, int32_t w,
               lv_text_align_t align, uint32_t colour)
{
    return Theme::label(parent, Theme::font(t), s, x, y, w, align, colour);
}

lv_obj_t* textOnBaseline(lv_obj_t* parent, Theme::Type t, const char* s, int32_t x,
                         int32_t baseline, int32_t w, lv_text_align_t align, uint32_t colour)
{
    lv_obj_t* l = text(parent, t, s, x, 0, w, align, colour);
    Theme::placeOnBaseline(l, Theme::font(t), baseline);
    return l;
}

void cell(lv_obj_t* parent, int32_t cx, int32_t w, int32_t labelY, const char* label,
          Theme::Type face, int32_t baseline, const char* value)
{
    text(parent, Theme::Type::Header, label, cx - w / 2, labelY, w);
    textOnBaseline(parent, face, value, cx - w / 2, baseline, w);
}

void fillScreen(lv_obj_t* root, uint32_t colour)
{
    lv_obj_set_style_bg_color(root, Theme::rgb(colour), LV_PART_MAIN);
    lv_obj_set_style_bg_opa(root, LV_OPA_COVER, LV_PART_MAIN);
}

uint32_t phaseColour(Race::Phase phase)
{
    switch (phase) {
        case Race::Phase::Rest: return P::kRestBlue;
        case Race::Phase::Out:  return P::kOutRed;
        case Race::Phase::Finished: return P::kDoneTeal;
        default:                return P::kRunLime;
    }
}

uint32_t warnColour(uint32_t secLeft, uint32_t normal)
{
    if (secLeft <= 10) {
        return P::kOutRed;
    }
    if (secLeft <= 60) {
        return P::kWarnAmber;
    }
    return normal;
}

// -----------------------------------------------------------------------------

Pill::Pill(lv_obj_t* parent, int32_t x, int32_t y, int32_t w, int32_t h, uint32_t fill,
           const char* s, Theme::Type face, uint32_t textColour)
{
    mBox = Theme::box(parent, x, y, w, h, fill, h / 2);
    mLabel = Theme::label(mBox, Theme::font(face), s, 0, 0, w, LV_TEXT_ALIGN_CENTER, textColour);
    lv_obj_align(mLabel, LV_ALIGN_CENTER, 0, 0);
}

void Pill::setText(const char* s)
{
    lv_label_set_text(mLabel, s);
}

void Pill::setFill(uint32_t fill)
{
    lv_obj_set_style_bg_color(mBox, Theme::rgb(fill), LV_PART_MAIN);
}

// -----------------------------------------------------------------------------

YardRing::YardRing(lv_obj_t* parent)
{
    using SDK::LVGL::kCx;
    using SDK::LVGL::kCy;
    mTrack = Theme::arc(parent, kCx, kCy, kRadius, kWidth, 0, 360, P::kMuted, false);
    mRun   = Theme::arc(parent, kCx, kCy, kRadius, kWidth, 0, 0, P::kRunLime, false);
    mRest  = Theme::arc(parent, kCx, kCy, kRadius, kWidth, 0, 0, P::kRestBlue, false);
    Theme::setHidden(mRun, true);
    Theme::setHidden(mRest, true);

    mTick = lv_line_create(parent);
    lv_obj_set_pos(mTick, 0, 0);
    lv_obj_set_style_line_width(mTick, 3, LV_PART_MAIN);
    lv_obj_set_style_line_color(mTick, Theme::rgb(P::kText), LV_PART_MAIN);
    lv_obj_set_style_line_rounded(mTick, false, LV_PART_MAIN);
    Theme::setHidden(mTick, true);
}

void YardRing::set(Race::Phase phase, uint32_t yardSec, uint32_t runSec, uint32_t secLeft)
{
    if (yardSec == 0) {
        yardSec = 1;
    }
    const uint32_t elapsed = secLeft >= yardSec ? 0 : yardSec - secLeft;
    auto deg = [yardSec](uint32_t s) {
        return static_cast<int32_t>((static_cast<uint64_t>(s > yardSec ? yardSec : s) * 360u) / yardSec);
    };

    const bool closed = phase == Race::Phase::Rest;
    const uint32_t runEnd = closed ? runSec : elapsed;
    const int32_t runDeg = deg(runEnd);
    const int32_t nowDeg = deg(elapsed);

    // The part still growing shows the warning colours.
    const uint32_t runColour = closed ? P::kRunLime : warnColour(secLeft, phaseColour(phase));
    Theme::setArcColor(mRun, runColour);
    Theme::setHidden(mRun, runDeg <= 0);
    if (runDeg > 0) {
        Theme::setArc(mRun, 0, runDeg);
    }

    Theme::setHidden(mRest, !closed || nowDeg <= runDeg);
    if (closed && nowDeg > runDeg) {
        Theme::setArcColor(mRest, warnColour(secLeft, P::kRestBlue));
        Theme::setArc(mRest, runDeg, nowDeg);
    }

    Theme::setHidden(mTick, !closed);
    if (closed) {
        // A short radial stroke across the ring at the close.
        const double a = (runDeg - 90) * 3.14159265358979 / 180.0;
        const double r0 = kRadius - kWidth / 2 - 5;
        const double r1 = kRadius + kWidth / 2 + 3;
        mTickPts[0] = { static_cast<lv_value_precise_t>(SDK::LVGL::kCx + r0 * std::cos(a)),
                        static_cast<lv_value_precise_t>(SDK::LVGL::kCy + r0 * std::sin(a)) };
        mTickPts[1] = { static_cast<lv_value_precise_t>(SDK::LVGL::kCx + r1 * std::cos(a)),
                        static_cast<lv_value_precise_t>(SDK::LVGL::kCy + r1 * std::sin(a)) };
        lv_line_set_points(mTick, mTickPts, 2);
    }
}

// -----------------------------------------------------------------------------

namespace
{
SDK::LVGL::WheelMenu::Fonts raceFonts()
{
    return { Theme::font(Theme::Type::Title), Theme::font(Theme::Type::Body),
             Theme::font(Theme::Type::Body) };
}
} // namespace

Wheel::Wheel(lv_obj_t* parent, const Item* items, uint16_t count)
    : SDK::LVGL::WheelMenu(parent, items, count, raceFonts())
{
    setAnimationMs(App::Config::kMenuAnimationMs);
    setBackground(P::kLens);
}

} // namespace RaceUi
