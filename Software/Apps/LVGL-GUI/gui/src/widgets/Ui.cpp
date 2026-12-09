/**
 ******************************************************************************
 * @file    Ui.cpp
 * @brief   The design system's components (see Ui.hpp).
 ******************************************************************************
 */

#include "gui/widgets/Ui.hpp"

#include <cctype>
#include <cstdio>

namespace Ui
{

namespace P = Theme::Palette;
using Theme::Type;

// =============================================================================
// Header
// =============================================================================

Header::Header(lv_obj_t* parent, const char* text)
{
    // 140 px wide: at y 20 the circle is about 130 px across, and capitals in
    // Regular 14 with 1 px spacing fit "HALF MARATHON" in about 120.
    mLabel = Theme::label(parent, Theme::font(Type::Header), "", (240 - kWidth) / 2, kY, kWidth,
                          LV_TEXT_ALIGN_CENTER, P::kText);
    lv_obj_set_style_text_letter_space(mLabel, 1, LV_PART_MAIN);
    setText(text);
}

void Header::setText(const char* text)
{
    char upper[32];
    std::size_t i = 0;
    for (; text != nullptr && text[i] != '\0' && i + 1 < sizeof(upper); ++i) {
        upper[i] = static_cast<char>(std::toupper(static_cast<unsigned char>(text[i])));
    }
    upper[i] = '\0';
    // Spaced capitals where they fit; a longer name ("LIGHTER LONG RUN") loses
    // the spacing rather than wrap onto a second line.
    lv_point_t size;
    lv_text_get_size(&size, upper, Theme::font(Type::Header), 1, 0, LV_COORD_MAX, LV_TEXT_FLAG_NONE);
    lv_obj_set_style_text_letter_space(mLabel, size.x <= kWidth ? 1 : 0, LV_PART_MAIN);
    lv_label_set_text(mLabel, upper);
}

void Header::setColour(uint32_t colour)
{
    lv_obj_set_style_text_color(mLabel, Theme::rgb(colour), LV_PART_MAIN);
}

// =============================================================================
// WeekDashes
// =============================================================================

namespace
{
constexpr int32_t kDoneH    = 4;
constexpr int32_t kCurrentH = 6;
constexpr int32_t kToComeH  = 2;
constexpr int32_t kBoxH     = kCurrentH;
constexpr int32_t kMinPitch = 3;   // 2 px dash + 1 px gap; below this (57+ weeks), one bar

void fillRect(lv_layer_t* layer, int32_t x1, int32_t y1, int32_t x2, int32_t y2, uint32_t color, int32_t radius)
{
    if (x2 < x1) {
        return;
    }
    lv_draw_rect_dsc_t dsc;
    lv_draw_rect_dsc_init(&dsc);
    dsc.bg_color = Theme::rgb(color);
    dsc.bg_opa   = LV_OPA_COVER;
    dsc.radius   = radius;
    const lv_area_t area { x1, y1, x2, y2 };
    lv_draw_rect(layer, &dsc, &area);
}
} // namespace

WeekDashes::WeekDashes(lv_obj_t* parent, int32_t centreY)
{
    mObj = Theme::container(parent, (240 - kWidth) / 2, centreY - kBoxH / 2, kWidth, kBoxH);
    lv_obj_add_event_cb(mObj, drawCb, LV_EVENT_DRAW_MAIN, this);
}

void WeekDashes::set(uint16_t total, uint16_t done, bool current)
{
    mTotal   = total;
    mDone    = done < total ? done : total;
    mCurrent = current && mDone < total;
    lv_obj_invalidate(mObj);
}

void WeekDashes::setVisible(bool visible)
{
    Theme::setHidden(mObj, !visible);
}

void WeekDashes::drawCb(lv_event_t* e)
{
    auto* self = static_cast<WeekDashes*>(lv_event_get_user_data(e));
    if (self->mTotal == 0) {
        return;
    }
    lv_layer_t* layer = lv_event_get_layer(e);
    lv_area_t box;
    lv_obj_get_coords(self->mObj, &box);
    const int32_t midY = box.y1 + kBoxH / 2;

    auto band = [&](int32_t x1, int32_t x2, int32_t h, uint32_t color) {
        fillRect(layer, x1, midY - h / 2, x2, midY - h / 2 + h - 1, color, h / 2);
    };

    const int32_t total = self->mTotal;
    if (kWidth / total < kMinPitch) {
        // Too many weeks for dashes: one bar, done / now / to come.
        const int32_t doneEnd = box.x1 + kWidth * self->mDone / total;
        band(box.x1, box.x2, kToComeH, P::kMuted);
        band(box.x1, doneEnd - 1, kDoneH, P::kDone);
        if (self->mCurrent) {
            band(doneEnd, doneEnd + 3, kCurrentH, P::kAccent);
        }
        return;
    }

    // Integer positions, so the dashes always span exactly kWidth.
    const int32_t pitch = kWidth / total;
    const int32_t gap   = pitch >= 6 ? 2 : 1;
    for (int32_t i = 0; i < total; ++i) {
        const int32_t x1 = box.x1 + kWidth * i / total;
        const int32_t x2 = box.x1 + kWidth * (i + 1) / total - gap - 1;
        if (i < self->mDone) {
            band(x1, x2, kDoneH, P::kDone);
        } else if (i == self->mDone && self->mCurrent) {
            band(x1, x2, kCurrentH, P::kAccent);
        } else {
            band(x1, x2, kToComeH, P::kMuted);
        }
    }
}

// =============================================================================
// ActionBand
// =============================================================================

ActionBand::ActionBand(lv_obj_t* parent, const char* primary, const char* secondary, int32_t y)
{
    mPrimaryPill.y   = y;
    mSecondaryPill.y = y + mPrimaryPill.h;
    const Rect& p = mPrimaryPill;
    const Rect& s = mSecondaryPill;
    mPill = Theme::box(parent, p.x, p.y, p.w, p.h, P::kAccent, LV_RADIUS_CIRCLE);
    // The labels sit on top of the pill, not inside it, so the pill can move
    // between them. Each is centred on its own pill position.
    mPrimary = Theme::label(parent, Theme::font(Type::Action), "", p.x, p.y, p.w);
    setPrimary(primary);
    if (secondary != nullptr) {
        const lv_font_t* body = Theme::font(Type::Body);
        // A longer secondary ("Run anyway", "Keep going") widens its pill,
        // centred, so the band never slides onto a word wider than itself.
        lv_point_t size;
        lv_text_get_size(&size, secondary, body, 0, 0, LV_COORD_MAX, LV_TEXT_FLAG_NONE);
        if (size.x + 28 > mSecondaryPill.w) {
            mSecondaryPill.w = size.x + 28;
            mSecondaryPill.x = (240 - mSecondaryPill.w) / 2;
        }
        mSecondary = Theme::label(parent, body, secondary, s.x - 20,
                                  s.y + (s.h - lv_font_get_line_height(body)) / 2, s.w + 40);
    }
    colourLabels();
}

ActionBand::~ActionBand()
{
    lv_anim_delete(this, nullptr);
}

void ActionBand::setVisible(bool visible)
{
    mVisible = visible;
    Theme::setHidden(mPill, !visible);
    Theme::setHidden(mPrimary, !visible);
    if (mSecondary != nullptr) {
        Theme::setHidden(mSecondary, !visible);
    }
}

void ActionBand::setPrimary(const char* text)
{
    const Rect& p = mPrimaryPill;
    const lv_font_t* f = Theme::fitFont(text, p.w - 20, { Theme::font(Type::Action), Theme::font(Type::Choice) });
    lv_obj_set_style_text_font(mPrimary, f, LV_PART_MAIN);
    lv_obj_set_y(mPrimary, p.y + (p.h - lv_font_get_line_height(f)) / 2);
    lv_label_set_text(mPrimary, text);
}

void ActionBand::focus(uint8_t index, bool animate)
{
    if (index > 0 && mSecondary == nullptr) {
        index = 0;
    }
    if (index == mFocus) {
        return;
    }
    mFocus = index;
    colourLabels();
    lv_anim_delete(this, nullptr);
    if (!animate) {
        place(mFocus == 0 ? mPrimaryPill : mSecondaryPill);
        return;
    }
    // 0 = on the primary, 256 = on the secondary; a short ease so the band
    // visibly travels in the two or three frames the 10 Hz display allows.
    lv_anim_t a;
    lv_anim_init(&a);
    lv_anim_set_var(&a, this);
    lv_anim_set_exec_cb(&a, &ActionBand::slideCb);
    lv_anim_set_values(&a, mFocus == 0 ? 256 : 0, mFocus == 0 ? 0 : 256);
    lv_anim_set_duration(&a, kSlideMs);
    lv_anim_set_path_cb(&a, lv_anim_path_ease_out);
    lv_anim_start(&a);
}

void ActionBand::slideCb(void* var, int32_t value)
{
    auto* self = static_cast<ActionBand*>(var);
    auto mix = [value](int32_t a, int32_t b) { return a + (b - a) * value / 256; };
    const Rect& p = self->mPrimaryPill;
    const Rect& s = self->mSecondaryPill;
    self->place({ mix(p.x, s.x), mix(p.y, s.y), mix(p.w, s.w), mix(p.h, s.h) });
}

void ActionBand::place(const Rect& r)
{
    lv_obj_set_pos(mPill, r.x, r.y);
    lv_obj_set_size(mPill, r.w, r.h);
}

void ActionBand::colourLabels()
{
    lv_obj_set_style_text_color(mPrimary, Theme::rgb(mFocus == 0 ? P::kOnAccent : P::kText), LV_PART_MAIN);
    if (mSecondary != nullptr) {
        lv_obj_set_style_text_color(mSecondary, Theme::rgb(mFocus == 1 ? P::kOnAccent : P::kText), LV_PART_MAIN);
    }
}

// =============================================================================
// ChoiceList
// =============================================================================

ChoiceList::ChoiceList(lv_obj_t* parent, const char* const* items, uint8_t count)
    : mCount(count < kMaxItems ? count : kMaxItems)
{
    const int32_t x = (240 - kPillW) / 2;
    mPill = Theme::box(parent, x, rowCentre(0) - kPillH / 2, kPillW, kPillH, P::kAccent, LV_RADIUS_CIRCLE);
    const int32_t textW = kPillW - 8;
    for (uint8_t i = 0; i < mCount; ++i) {
        // Every answer the app asks fits Choice ("Half marathon" is 150 px);
        // Body is only a safety net.
        const lv_font_t* f = Theme::fitFont(items[i], textW, { Theme::font(Type::Choice), Theme::font(Type::Body) });
        mLabels[i] = Theme::label(parent, f, items[i], x + 4, rowCentre(i) - lv_font_get_line_height(f) / 2,
                                  textW, LV_TEXT_ALIGN_CENTER, P::kText);
    }
    colourLabels();
}

ChoiceList::~ChoiceList()
{
    lv_anim_delete(this, nullptr);
}

int32_t ChoiceList::rowCentre(uint8_t index) const
{
    // The rows centred as a block on kCentreY: 2 rows at 106 and 142, 4 from 70 to 178.
    return kCentreY - (mCount - 1) * kPitch / 2 + index * kPitch;
}

void ChoiceList::select(uint8_t index, bool animate)
{
    if (index >= mCount) {
        return;
    }
    const int32_t from = lv_obj_get_y(mPill);
    mSelected = index;
    colourLabels();
    lv_anim_delete(this, nullptr);
    const int32_t to = rowCentre(index) - kPillH / 2;
    if (!animate || from == to) {
        lv_obj_set_y(mPill, to);
        return;
    }
    lv_anim_t a;
    lv_anim_init(&a);
    lv_anim_set_var(&a, this);
    lv_anim_set_exec_cb(&a, &ChoiceList::slideCb);
    lv_anim_set_values(&a, from, to);
    lv_anim_set_duration(&a, kSlideMs);
    lv_anim_set_path_cb(&a, lv_anim_path_ease_out);
    lv_anim_start(&a);
}

void ChoiceList::setText(uint8_t index, const char* text)
{
    if (index >= mCount) {
        return;
    }
    const lv_font_t* f = Theme::fitFont(text, kPillW - 8, { Theme::font(Type::Choice), Theme::font(Type::Body) });
    lv_obj_set_style_text_font(mLabels[index], f, LV_PART_MAIN);
    lv_obj_set_y(mLabels[index], rowCentre(index) - lv_font_get_line_height(f) / 2);
    lv_label_set_text(mLabels[index], text);
}

void ChoiceList::slideCb(void* var, int32_t value)
{
    lv_obj_set_y(static_cast<ChoiceList*>(var)->mPill, value);
}

void ChoiceList::colourLabels()
{
    for (uint8_t i = 0; i < mCount; ++i) {
        lv_obj_set_style_text_color(mLabels[i], Theme::rgb(i == mSelected ? P::kOnAccent : P::kText), LV_PART_MAIN);
    }
}

// =============================================================================
// ListRow
// =============================================================================

ListRow::ListRow(lv_obj_t* parent, int32_t x, int32_t y, int32_t w, Theme::Type face)
    : mX(x)
    , mY(y)
    , mW(w)
    , mFace(face)
{
    mBar  = Theme::box(parent, x, y + 6, 4, kHeight - 12, P::kMuted, 2);
    mText = Theme::label(parent, Theme::font(face), "", x + kTextGap, y + 2, w - kTextGap, LV_TEXT_ALIGN_LEFT,
                         P::kText);
    mSub  = Theme::label(parent, Theme::font(Type::Caption), "", x + kTextGap, y + 24, w - kTextGap,
                         LV_TEXT_ALIGN_LEFT, P::kText);
    Theme::setHidden(mSub, true);
}

void ListRow::set(const char* text, const char* sub, uint32_t barColor, int32_t indent, bool hollow)
{
    const bool hasSub = sub != nullptr && sub[0] != '\0';
    const int32_t textW = mW - kTextGap - indent;
    // A hollow bar (a jog) is a little wider, centred on the same line, so its
    // outline shows.
    lv_obj_set_style_bg_color(mBar, Theme::rgb(barColor), LV_PART_MAIN);
    lv_obj_set_style_bg_opa(mBar, hollow ? LV_OPA_TRANSP : LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_set_style_border_color(mBar, Theme::rgb(barColor), LV_PART_MAIN);
    lv_obj_set_style_border_opa(mBar, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_set_style_border_width(mBar, hollow ? 2 : 0, LV_PART_MAIN);
    lv_obj_set_pos(mBar, mX + indent - (hollow ? 1 : 0), mY + 6);
    lv_obj_set_width(mBar, hollow ? 6 : 4);
    lv_obj_set_height(mBar, (hasSub ? kHeightSub : kHeight) - 12);

    // The text is written to fit its face (the preview's lines are checked by
    // the host tests); stepping down a size is only a safety net.
    const lv_font_t* face = Theme::font(mFace);
    lv_obj_set_style_text_font(mText, Theme::fitFont(text, textW, { face, Theme::font(Type::Header) }),
                               LV_PART_MAIN);
    lv_obj_set_pos(mText, mX + kTextGap + indent, hasSub ? mY + 2 : mY + (kHeight - lv_font_get_line_height(face)) / 2);
    lv_obj_set_width(mText, textW);
    lv_label_set_text(mText, text);

    Theme::setHidden(mSub, !hasSub);
    if (hasSub) {
        lv_obj_set_pos(mSub, mX + kTextGap + indent, mY + 24);
        lv_obj_set_width(mSub, textW);
        lv_label_set_text(mSub, sub);
    }
}

void ListRow::setVisible(bool visible)
{
    Theme::setHidden(mBar, !visible);
    Theme::setHidden(mText, !visible);
    if (!visible) {
        Theme::setHidden(mSub, true);
    }
}

// =============================================================================
// ReportCard
// =============================================================================

ReportCard::ReportCard(lv_obj_t* parent)
{
    // Top to bottom inside the circle, between the Header and an action band
    // at kBandY. The lines sit in the widest part of the circle, clear of the
    // button hint arcs.
    // set() places them.
    mCaption = Theme::label(parent, Theme::font(Type::Caption), "", 30, kTop, 180, LV_TEXT_ALIGN_CENTER,
                            P::kText);
    for (uint8_t i = 0; i < kMaxLines; ++i) {
        mLines[i] = Theme::label(parent, Theme::font(i == 0 ? Type::Choice : Type::Caption), "",
                                 (240 - kLineWidth) / 2, kTop, kLineWidth, LV_TEXT_ALIGN_CENTER, P::kText);
    }
    mRule = Theme::hline(parent, 45, kTop, 150, P::kDone);
    mPlan = Theme::label(parent, Theme::font(Type::Body), "", (240 - kPlanWidth) / 2, kTop, kPlanWidth,
                         LV_TEXT_ALIGN_CENTER, P::kText);
}

void ReportCard::set(const char* caption, const char* const* lines, uint8_t count, const char* plan)
{
    lv_label_set_text(mCaption, caption != nullptr ? caption : "");

    // The headline in Choice size, the lines below it in one face so they
    // read as one block: Body if both fit it, else Caption. The host tests
    // check every line the report can say fits its face.
    if (count > kMaxLines) {
        count = kMaxLines;
    }
    const lv_font_t* body = Theme::font(Type::Body);
    const lv_font_t* face = body;
    for (uint8_t i = 1; i < count; ++i) {
        if (Theme::fitFont(lines[i], kLineWidth, { body, Theme::font(Type::Caption) }) != body) {
            face = Theme::font(Type::Caption);
            break;
        }
    }
    // Stack what is shown with fixed gaps, from 0, then centre the block in
    // the space the full report fills: nothing left out leaves a gap.
    const bool hasCaption = caption != nullptr && caption[0] != '\0';
    const bool hasPlan    = plan != nullptr && plan[0] != '\0';
    int32_t lineY[kMaxLines] {};
    int32_t y      = hasCaption ? kCaptionStep : 0;
    int32_t bottom = 0;
    for (uint8_t i = 0; i < count; ++i) {
        lineY[i] = y;
        bottom   = y + (i == 0 ? kHeadHeight : kPitch);
        y       += i == 0 ? kHeadStep : kPitch;
    }
    const int32_t ruleY = bottom + kRuleGap;
    const int32_t planY = ruleY + kRuleGap;
    if (hasPlan) {
        bottom = planY + kPlanHeight;
    }
    const int32_t top = kTop + (bottom < kFullHeight ? (kFullHeight - bottom) / 2 : 0);

    Theme::setHidden(mCaption, !hasCaption);
    lv_obj_set_y(mCaption, top);
    for (uint8_t i = 0; i < kMaxLines; ++i) {
        const bool shown = i < count;
        Theme::setHidden(mLines[i], !shown);
        if (shown) {
            if (i > 0) {
                lv_obj_set_style_text_font(mLines[i], face, LV_PART_MAIN);
            }
            lv_obj_set_y(mLines[i], top + lineY[i]);
            lv_label_set_text(mLines[i], lines[i]);
        }
    }

    Theme::setHidden(mRule, !hasPlan);
    Theme::setHidden(mPlan, !hasPlan);
    if (hasPlan) {
        lv_obj_set_y(mRule, top + ruleY);
        lv_obj_set_y(mPlan, top + planY);
        lv_obj_set_style_text_font(mPlan, Theme::fitFont(plan, kPlanWidth, { Theme::font(Type::Body),
                                                                            Theme::font(Type::Caption) }),
                                   LV_PART_MAIN);
        lv_label_set_text(mPlan, plan);
    }
}

// =============================================================================
// Mark
// =============================================================================

namespace
{
lv_obj_t* strokeLine(lv_obj_t* parent, int32_t width)
{
    lv_obj_t* line = lv_line_create(parent);
    lv_obj_set_style_line_width(line, width, LV_PART_MAIN);
    lv_obj_set_style_line_rounded(line, true, LV_PART_MAIN);
    lv_obj_set_style_line_color(line, Theme::rgb(P::kOnAccent), LV_PART_MAIN);
    return line;
}

lv_point_precise_t pt(int32_t x, int32_t y)
{
    return lv_point_precise_t { static_cast<lv_value_precise_t>(x), static_cast<lv_value_precise_t>(y) };
}
} // namespace

Mark::Mark(lv_obj_t* parent, int32_t cx, int32_t cy, int32_t radius)
    : mCx(cx)
    , mCy(cy)
    , mRadius(radius)
{
    mCircle = Theme::dot(parent, cx, cy, radius, P::kDone);
    const int32_t stroke = radius >= 12 ? radius / 4 : 2;
    mLineA  = strokeLine(parent, stroke);
    mLineB  = strokeLine(parent, stroke);
    set(Kind::DOT, P::kDone);
}

void Mark::placeLines()
{
    // Points inside the circle's 2r box. The tick's short stroke goes down
    // to the right, its long one up to the top right; the cross is two
    // diagonals.
    const int32_t r = mRadius;
    if (mKind == Kind::CROSS) {
        mPointsA[0] = pt(r * 13 / 20, r * 13 / 20);
        mPointsA[1] = pt(r * 27 / 20, r * 27 / 20);
        mPointsB[0] = pt(r * 27 / 20, r * 13 / 20);
        mPointsB[1] = pt(r * 13 / 20, r * 27 / 20);
        lv_line_set_points(mLineA, mPointsA, 2);
        lv_line_set_points(mLineB, mPointsB, 2);
    } else {
        mPointsA[0] = pt(r * 11 / 20, r * 21 / 20);
        mPointsA[1] = pt(r * 18 / 20, r * 28 / 20);
        mPointsA[2] = pt(r * 30 / 20, r * 14 / 20);
        lv_line_set_points(mLineA, mPointsA, 3);
    }
    for (lv_obj_t* line : { mLineA, mLineB }) {
        lv_obj_set_pos(line, mCx - r, mCy - r);
        lv_obj_set_size(line, 2 * r + 1, 2 * r + 1);
    }
}

void Mark::set(Kind kind, uint32_t colour)
{
    mKind = kind;
    const bool ring = kind == Kind::RING;
    lv_obj_set_style_bg_opa(mCircle, ring ? LV_OPA_TRANSP : LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_set_style_bg_color(mCircle, Theme::rgb(colour), LV_PART_MAIN);
    lv_obj_set_style_border_width(mCircle, ring ? 2 : 0, LV_PART_MAIN);
    lv_obj_set_style_border_color(mCircle, Theme::rgb(colour), LV_PART_MAIN);
    lv_obj_set_style_border_opa(mCircle, LV_OPA_COVER, LV_PART_MAIN);
    placeLines();
    setVisible(mVisible);
}

void Mark::moveTo(int32_t cx, int32_t cy)
{
    mCx = cx;
    mCy = cy;
    lv_obj_set_pos(mCircle, cx - mRadius, cy - mRadius);
    placeLines();
}

void Mark::setVisible(bool visible)
{
    mVisible = visible;
    Theme::setHidden(mCircle, !visible);
    Theme::setHidden(mLineA, !visible || mKind == Kind::DOT || mKind == Kind::RING);
    Theme::setHidden(mLineB, !visible || mKind != Kind::CROSS);
}

// =============================================================================
// Ring
// =============================================================================

Ring::Ring(lv_obj_t* parent, int32_t cy, int32_t radius, int32_t width, uint32_t colour)
{
    mTrack = Theme::arc(parent, 120, cy, radius, width, 0, 360, P::kMuted);
    mArc   = Theme::arc(parent, 120, cy, radius, width, 0, 360, colour);
    set(1000);
}

void Ring::set(uint32_t permille)
{
    if (permille > 1000) {
        permille = 1000;
    }
    // Whole degrees only: at 10 frames a second a finer step is never seen.
    const uint32_t deg = permille * 360u / 1000u;
    if (deg == mShown) {
        return;
    }
    mShown = deg;
    Theme::setHidden(mArc, deg == 0);
    if (deg > 0) {
        Theme::setArc(mArc, 0, static_cast<int32_t>(deg));
    }
}

// =============================================================================
// Bar
// =============================================================================

Bar::Bar(lv_obj_t* parent, int32_t y, int32_t width, int32_t height)
    : mWidth(width)
{
    mTrack = Theme::box(parent, (240 - width) / 2, y, width, height, P::kMuted, height / 2);
    mFill  = Theme::box(parent, (240 - width) / 2, y, height, height, P::kRun, height / 2);
    Theme::setHidden(mFill, true);
}

void Bar::set(uint32_t permille, uint32_t colour)
{
    if (permille > 1000) {
        permille = 1000;
    }
    const int32_t w = mWidth * static_cast<int32_t>(permille) / 1000;
    lv_obj_set_style_bg_color(mFill, Theme::rgb(colour), LV_PART_MAIN);
    if (w != mFilled) {
        mFilled = w;
        // Below the bar's height the rounded ends would draw wider than asked.
        const int32_t h = lv_obj_get_height(mTrack);
        Theme::setHidden(mFill, w < h / 2);
        lv_obj_set_width(mFill, w < h ? h : w);
    }
}

void Bar::moveTo(int32_t y)
{
    lv_obj_set_y(mTrack, y);
    lv_obj_set_y(mFill, y);
}

void Bar::setVisible(bool visible)
{
    Theme::setHidden(mTrack, !visible);
    Theme::setHidden(mFill, !visible || mFilled < lv_obj_get_height(mTrack) / 2);
}

// =============================================================================
// Chevron
// =============================================================================

Chevron::Chevron(lv_obj_t* parent, int32_t cx, int32_t y)
{
    mPoints[0] = pt(1, 1);
    mPoints[1] = pt(7, 6);
    mPoints[2] = pt(13, 1);
    mLine = lv_line_create(parent);
    lv_line_set_points(mLine, mPoints, 3);
    lv_obj_set_pos(mLine, cx - 7, y);
    lv_obj_set_size(mLine, 15, 8);
    lv_obj_set_style_line_width(mLine, 2, LV_PART_MAIN);
    lv_obj_set_style_line_rounded(mLine, true, LV_PART_MAIN);
    lv_obj_set_style_line_color(mLine, Theme::rgb(P::kText), LV_PART_MAIN);
}

void Chevron::setVisible(bool visible)
{
    Theme::setHidden(mLine, !visible);
}

// =============================================================================
// AlertBanner
// =============================================================================

AlertBanner::AlertBanner(lv_obj_t* parent)
{
    mBox   = Theme::box(parent, kX, kY, kW, kH, P::kAccent, kH / 2);
    mTitle = Theme::label(mBox, Theme::font(Type::Choice), "", 8, 4, kW - 16, LV_TEXT_ALIGN_CENTER, P::kOnAccent);
    mSub   = Theme::label(mBox, Theme::font(Type::Body), "", 8, 29, kW - 16, LV_TEXT_ALIGN_CENTER, P::kOnAccent);
    Theme::setHidden(mBox, true);
}

AlertBanner::~AlertBanner()
{
    if (mTimer) {
        lv_timer_delete(mTimer);
    }
}

void AlertBanner::show(const char* title, const char* sub, uint32_t ms)
{
    lv_obj_set_style_text_font(mTitle, Theme::fitFont(title, kW - 16, { Theme::font(Type::Choice),
                                                                      Theme::font(Type::Body) }),
                               LV_PART_MAIN);
    lv_obj_set_style_text_font(mSub, Theme::fitFont(sub, kW - 16, { Theme::font(Type::Body),
                                                                  Theme::font(Type::Caption) }),
                               LV_PART_MAIN);
    lv_label_set_text(mTitle, title);
    lv_label_set_text(mSub, sub);
    lv_obj_move_foreground(mBox);
    Theme::setHidden(mBox, false);
    if (mTimer) {
        lv_timer_set_period(mTimer, ms);
        lv_timer_reset(mTimer);
        return;
    }
    mTimer = lv_timer_create(&AlertBanner::hideCb, ms, this);
    lv_timer_set_repeat_count(mTimer, 1);
}

void AlertBanner::hideCb(lv_timer_t* t)
{
    auto* self   = static_cast<AlertBanner*>(lv_timer_get_user_data(t));
    self->mTimer = nullptr;   // one-shot: LVGL deletes it after this call
    Theme::setHidden(self->mBox, true);
}

} // namespace Ui
