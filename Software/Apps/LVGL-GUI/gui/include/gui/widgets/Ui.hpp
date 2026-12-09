/**
 ******************************************************************************
 * @file    Ui.hpp
 * @brief   The design system's components, shared by every screen.
 *
 * The comments below give general examples; BCKYRD's own uses are in the
 * race screens.
 *
 * Colours and text styles come from Theme::Palette and Theme::Type. Each
 * component follows the Widgets.hpp pattern: a small class that creates
 * LVGL objects on a parent, keeps the handles it needs and is owned by the
 * parent's tree (deleting the screen deletes them). All shapes are LVGL
 * primitives, no bitmaps, and everything stays inside the round screen.
 *
 *   Header      the screen's name in spaced capitals at the top
 *   WeekDashes  one dash per plan week: done, now, to come
 *   ActionBand  the amber primary band and a secondary action below it
 *   ChoiceList  up to four answers, the chosen one on the amber pill
 *   ListRow     a coloured bar, a line of text and an optional second line
 *   ReportCard  a check-in report: caption, up to three lines, the plan line
 *   Mark        a round mark: a tick or cross on a filled circle, or a ring
 *   Ring        a thin ring that fills or empties (countdown, hold to confirm)
 *   Bar         a thin progress bar
 *   Chevron     a small arrow pointing down: there is more below
 *   AlertBanner a target alert over the lower part of the run screen
 *
 * All text is white (black on the amber pill): size and weight make the
 * hierarchy, never a grey.
 ******************************************************************************
 */

#ifndef UI_HPP
#define UI_HPP

#include <cstdint>
#include <memory>

#include "lvgl.h"

#include "gui/theme/Theme.hpp"

namespace Ui
{

/// The outline of a hollow shape.
constexpr int32_t kHollowBorder = 4;

// -----------------------------------------------------------------------------
/// The name at the top of a screen, in spaced capitals, low enough to be clear
/// of the round edge.
class Header
{
public:
    static constexpr int32_t kY     = 20;
    static constexpr int32_t kWidth = 140;   ///< at y 20 the circle is about 130 px across

    explicit Header(lv_obj_t* parent, const char* text = "");
    void setText(const char* text);   ///< shown in capitals
    void setColour(uint32_t colour);  ///< black on a coloured screen (the change alerts)

private:
    lv_obj_t* mLabel = nullptr;
};

// -----------------------------------------------------------------------------
/// One dash per plan week in a 170 px band. Done weeks are full-height teal,
/// the week in progress a taller amber dash, weeks to come thin dark grey, so
/// the three differ in shape as well as colour. The dashes get thinner as the
/// plan gets longer; past 56 weeks they become one continuous bar. Drawn by one
/// object in its draw event, not one object per dash.
class WeekDashes
{
public:
    static constexpr int32_t kWidth = 170;   ///< at y 44 the circle is ~185 px across

    WeekDashes(lv_obj_t* parent, int32_t centreY);

    /// @p total weeks, @p done of them finished. @p current: the week after
    /// the done ones is in progress (false once the plan is complete).
    void set(uint16_t total, uint16_t done, bool current);
    void setVisible(bool visible);

private:
    static void drawCb(lv_event_t* e);

    lv_obj_t* mObj     = nullptr;
    uint16_t  mTotal   = 0;
    uint16_t  mDone    = 0;
    bool      mCurrent = false;
};

// -----------------------------------------------------------------------------
/// The primary action, an amber pill with black text, and an optional
/// secondary action as plain text below it. The pill marks what Select does:
/// focus(1) slides it down onto the secondary action, focus(0) back up.
class ActionBand
{
public:
    static constexpr int32_t kHomeY = 146;   ///< the pill's top on Home

    /// @p y: the pill's top. The secondary action sits right below it, so
    /// only a band without one may go lower than kHomeY.
    ActionBand(lv_obj_t* parent, const char* primary, const char* secondary = nullptr,
               int32_t y = kHomeY);
    ~ActionBand();

    void    setVisible(bool visible);
    /// New text for the pill, in Action size, or a size smaller if it is too wide.
    void    setPrimary(const char* text);
    void    focus(uint8_t index, bool animate = true);   ///< 0 primary, 1 secondary
    uint8_t focused() const { return mFocus; }
    bool    hasSecondary() const { return mSecondary != nullptr; }

private:
    struct Rect { int32_t x, y, w, h; };
    static constexpr Rect kPrimaryPill   { 38, kHomeY, 164, 42 };   ///< clear of the side hint arcs
    static constexpr Rect kSecondaryPill { 65, kHomeY + 42, 110, 32 };
    static constexpr uint32_t kSlideMs = 200;

    static void slideCb(void* var, int32_t value);
    void place(const Rect& r);
    void colourLabels();

    Rect      mPrimaryPill   = kPrimaryPill;
    Rect      mSecondaryPill = kSecondaryPill;
    lv_obj_t* mPill      = nullptr;
    lv_obj_t* mPrimary   = nullptr;
    lv_obj_t* mSecondary = nullptr;
    uint8_t   mFocus     = 0;
    bool      mVisible   = true;
};

// -----------------------------------------------------------------------------
/// A question's answers, stacked in the centre in Choice size. The chosen one
/// sits on the amber pill in black, as Home's Start does, and the pill slides
/// to the next answer when Up or Down moves it. Every answer is on screen at
/// once. The pill is as wide as Home's (x 38 to 202), which keeps it clear of
/// the button hint arcs on the first row of four (y 54) and the last (y 194).
class ChoiceList
{
public:
    static constexpr uint8_t kMaxItems = 4;

    ChoiceList(lv_obj_t* parent, const char* const* items, uint8_t count);
    ~ChoiceList();

    void    select(uint8_t index, bool animate = true);
    uint8_t selected() const { return mSelected; }
    uint8_t count() const { return mCount; }
    /// New text for answer @p index (Settings: "Target alerts: On").
    void    setText(uint8_t index, const char* text);

private:
    static constexpr int32_t  kPitch   = 36;
    static constexpr int32_t  kPillW   = 164;
    static constexpr int32_t  kPillH   = 32;
    static constexpr int32_t  kCentreY = 124;   ///< a little below the middle, under the header
    static constexpr uint32_t kSlideMs = 200;

    int32_t rowCentre(uint8_t index) const;
    static void slideCb(void* var, int32_t value);
    void colourLabels();

    lv_obj_t* mPill = nullptr;
    lv_obj_t* mLabels[kMaxItems] {};
    uint8_t   mCount    = 0;
    uint8_t   mSelected = 0;
};

// -----------------------------------------------------------------------------
/// A list line: a short vertical bar in the row's colour, the text beside it,
/// and an optional second line in Caption. The text always says what the
/// colour means ("Walk 1:30", "Run 2  Done"), so the bar is only a second cue.
class ListRow
{
public:
    static constexpr int32_t kHeight    = 30;   ///< one line
    static constexpr int32_t kHeightSub = 46;   ///< with a second line
    static constexpr int32_t kTextGap   = 10;   ///< from the bar's left edge to the text

    /// @p face: the main line's text style (Body unless a list needs every
    /// line in a smaller one).
    ListRow(lv_obj_t* parent, int32_t x, int32_t y, int32_t w, Theme::Type face = Theme::Type::Body);

    /// @p indent moves the bar and text right, for lines inside a group.
    /// @p hollow: the bar is an outline (an easy jog).
    void set(const char* text, const char* sub, uint32_t barColor, int32_t indent = 0, bool hollow = false);
    void setVisible(bool visible);

private:
    int32_t   mX = 0;
    int32_t   mY = 0;
    int32_t   mW = 0;
    Theme::Type mFace = Theme::Type::Body;
    lv_obj_t* mBar  = nullptr;
    lv_obj_t* mText = nullptr;
    lv_obj_t* mSub  = nullptr;
};

// -----------------------------------------------------------------------------
/// A check-in report (build Phase C): a caption ("Last 3 runs"), the first
/// line as the headline ("Ran 18 of 20 min"), up to two more lines below it
/// in a smaller face ("Heart rate mostly zone 2", "Pace held steady"), a teal
/// rule and the plan line ("Plan: 25 weeks (was 26)"), all in white. The
/// parts are stacked with fixed gaps and the block is centred between the
/// header and the band, so a report with fewer lines closes up rather than
/// leaving a gap. Put a Header above it and an ActionBand at kBandY below it.
class ReportCard
{
public:
    static constexpr uint8_t kMaxLines  = 3;
    static constexpr int32_t kLineWidth = 200;   ///< CheckIn::kLineWidth
    static constexpr int32_t kPlanWidth = 210;   ///< CheckIn::kPlanWidth
    static constexpr int32_t kBandY     = 174;   ///< the action band's top, below the plan line

    explicit ReportCard(lv_obj_t* parent);

    /// @p caption and @p plan may be empty; with no plan line there is no rule.
    void set(const char* caption, const char* const* lines, uint8_t count, const char* plan);

private:
    // The full report, top to bottom: caption at 40, headline at 63, lines
    // at 93 and 115, rule at 143, plan at 149, ending at the band (174).
    static constexpr int32_t kTop         = 40;
    static constexpr int32_t kFullHeight  = kBandY - kTop;
    static constexpr int32_t kCaptionStep = 23;   ///< caption to headline
    static constexpr int32_t kHeadStep    = 30;   ///< headline to the next line
    static constexpr int32_t kPitch       = 22;   ///< line to line
    static constexpr int32_t kRuleGap     = 6;    ///< last line's bottom to the rule, rule to the plan
    static constexpr int32_t kHeadHeight  = 28;
    static constexpr int32_t kPlanHeight  = 25;

    lv_obj_t* mCaption = nullptr;
    lv_obj_t* mLines[kMaxLines] {};
    lv_obj_t* mRule    = nullptr;
    lv_obj_t* mPlan    = nullptr;
};

// -----------------------------------------------------------------------------
/// A round mark centred on (cx, cy): a tick or a cross in black on a filled
/// circle, or a hollow ring. Done, next and to come differ in shape, not
/// only colour.
class Mark
{
public:
    enum class Kind : uint8_t { TICK, CROSS, DOT, RING };

    Mark(lv_obj_t* parent, int32_t cx, int32_t cy, int32_t radius);

    void set(Kind kind, uint32_t colour);
    void moveTo(int32_t cx, int32_t cy);
    void setVisible(bool visible);

private:
    void placeLines();

    lv_obj_t*          mCircle = nullptr;
    lv_obj_t*          mLineA  = nullptr;   ///< the tick, or one stroke of the cross
    lv_obj_t*          mLineB  = nullptr;   ///< the cross's other stroke
    lv_point_precise_t mPointsA[3] {};
    lv_point_precise_t mPointsB[2] {};
    int32_t            mCx = 0;
    int32_t            mCy = 0;
    int32_t            mRadius = 0;
    Kind               mKind = Kind::DOT;
    bool               mVisible = true;
};

// -----------------------------------------------------------------------------
/// A thin ring round the centre of the screen, inside the button hint arcs:
/// a dark grey track and an arc in @p colour from 12 o'clock, clockwise.
class Ring
{
public:
    Ring(lv_obj_t* parent, int32_t cy, int32_t radius, int32_t width, uint32_t colour);

    /// How much of the ring shows, 0 to 1000.
    void set(uint32_t permille);

private:
    lv_obj_t* mTrack = nullptr;
    lv_obj_t* mArc   = nullptr;
    uint32_t  mShown = 1001;
};

// -----------------------------------------------------------------------------
/// A thin progress bar, centred: a dark grey track filled from the left.
class Bar
{
public:
    Bar(lv_obj_t* parent, int32_t y, int32_t width, int32_t height = 6);

    void set(uint32_t permille, uint32_t colour);
    void setVisible(bool visible);
    void moveTo(int32_t y);

private:
    lv_obj_t* mTrack = nullptr;
    lv_obj_t* mFill  = nullptr;
    int32_t   mWidth = 0;
    int32_t   mFilled = -1;
};

// -----------------------------------------------------------------------------
/// A target alert over the lower part of the run screen, for a few seconds:
/// black on an amber band, the advice ("Ease off") and the target ("Up to
/// zone 2") below it. The time left and the segment type above stay in view.
class AlertBanner
{
public:
    // Over the bar and the Next line, inside the side button hints.
    static constexpr int32_t kY = 150;
    static constexpr int32_t kH = 58;
    static constexpr int32_t kX = 34;
    static constexpr int32_t kW = 172;

    explicit AlertBanner(lv_obj_t* parent);
    ~AlertBanner();

    /// Show @p title and @p sub for @p ms, then hide.
    void show(const char* title, const char* sub, uint32_t ms);
    bool visible() const { return mTimer != nullptr; }

private:
    static void hideCb(lv_timer_t* t);

    lv_obj_t*   mBox   = nullptr;
    lv_obj_t*   mTitle = nullptr;
    lv_obj_t*   mSub   = nullptr;
    lv_timer_t* mTimer = nullptr;
};

// -----------------------------------------------------------------------------
/// A small white arrow pointing down, centred at (cx, y): Down leads on.
class Chevron
{
public:
    Chevron(lv_obj_t* parent, int32_t cx, int32_t y);
    void setVisible(bool visible);

private:
    lv_obj_t*          mLine = nullptr;
    lv_point_precise_t mPoints[3] {};
};

} // namespace Ui

#endif // UI_HPP
