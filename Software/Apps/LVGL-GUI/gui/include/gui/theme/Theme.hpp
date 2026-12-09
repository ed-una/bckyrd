/**
 ******************************************************************************
 * @file    Theme.hpp
 * @brief   BCKYRD's design system (its palette and type scale) and the
 *          Run app's fonts, plus the SDK's LVGL drawing helpers.
 *
 * The helpers themselves live in the SDK (SDK/GUI/LVGL/Draw.hpp) and are
 * pulled into this namespace so the screens write Theme::label(...) and
 * Theme::arc(...).
 *
 * Two ways to name a face live side by side while BCKYRD is built:
 *  - Theme::Font, RunLVGL's list of faces, which its screens still use;
 *  - Theme::Type, the design system's type scale, which every
 *    BCKYRD screen uses. Theme::Font goes when the last RunLVGL screen does.
 *
 * Colours come from the SDK's 64-colour palette (SDK/GUI/Color.hpp): the
 * display keeps two bits per channel, so those values render exactly.
 ******************************************************************************
 */

#ifndef THEME_HPP
#define THEME_HPP

#include <cstdint>
#include <initializer_list>

#include "lvgl.h"

#include "SDK/GUI/Color.hpp"
#include "SDK/GUI/LVGL/Draw.hpp"

namespace Theme
{

/// The Poppins faces the Run app uses, by weight and pixel size.
enum class Font : uint8_t {
    Italic18,
    Italic20,
    Light60,
    Medium18,
    Medium25,
    Medium40,
    Regular14,
    Regular16,
    Regular18,
    SemiBold20,
    SemiBold25,
    SemiBold30,
    SemiBold40,
    SemiBold60,
};

const lv_font_t* font(Font f);

// The SDK's drawing helpers, under the app's name for them.
using SDK::LVGL::Draw::rgb;
using SDK::LVGL::Draw::arcAngle;
using SDK::LVGL::Draw::init;
using SDK::LVGL::Draw::applyScreen;
using SDK::LVGL::Draw::setHidden;
using SDK::LVGL::Draw::container;
using SDK::LVGL::Draw::label;
using SDK::LVGL::Draw::hline;
using SDK::LVGL::Draw::vline;
using SDK::LVGL::Draw::box;
using SDK::LVGL::Draw::image;
using SDK::LVGL::Draw::imageTinted;
using SDK::LVGL::Draw::tint;
using SDK::LVGL::Draw::dot;
using SDK::LVGL::Draw::arc;
using SDK::LVGL::Draw::setArc;
using SDK::LVGL::Draw::setArcColor;

/// Draw::label() with one of the app's faces.
inline lv_obj_t* label(lv_obj_t* parent, Font f, const char* text,
                       int32_t x, int32_t y, int32_t w,
                       lv_text_align_t align = LV_TEXT_ALIGN_CENTER,
                       uint32_t color = SDK::GUI::Color::WHITE)
{
    return SDK::LVGL::Draw::label(parent, font(f), text, x, y, w, align, color);
}

// -----------------------------------------------------------------------------
// The design system. Every BCKYRD
// screen takes its colours and text styles from here.
// -----------------------------------------------------------------------------

/// The palette: a few of the display's 64 colours (ABGR2222, four levels a
/// channel, so each renders exactly). Each colour has one meaning, and no
/// screen relies on colour alone: the words RUN, REST, OUT and so on are
/// always on screen too.
///
/// All text is white, or black on a filled colour; hierarchy comes from size
/// and weight only. Grey text is not readable on the watch, so the greys are
/// for shapes only.
///
/// The comments give each colour's two-bit levels (red, green, blue) and how
/// the panel shows it (levels 0, 1, 2, 3 light as 00, 55, AA, FF).
namespace Palette
{
constexpr uint32_t kBackground = SDK::GUI::Color::BLACK;        ///< 0,0,0
constexpr uint32_t kText       = SDK::GUI::Color::WHITE;        ///< 3,3,3  FFFFFF  all text
constexpr uint32_t kNeutral    = SDK::GUI::Color::GRAY;         ///< 2,2,2  AAAAAA  shapes only
constexpr uint32_t kMuted      = SDK::GUI::Color::GRAY_DARK;    ///< 1,1,1  555555  shapes only: ring tracks
constexpr uint32_t kOnColour   = SDK::GUI::Color::BLACK;        ///< text on any filled colour
constexpr uint32_t kRunLime    = SDK::GUI::Color::LIME;         ///< 2,3,0  AAFF00  RUN: the yard being run
constexpr uint32_t kRestBlue   = SDK::GUI::Color::CORNFLOWER;   ///< 1,2,3  5599FF  REST: yard closed, waiting
constexpr uint32_t kWarnAmber  = SDK::GUI::Color::YELLOW_DARK;  ///< 3,2,0  FFAA00  warnings: 5 min, 1 min, last minute
constexpr uint32_t kOutRed     = SDK::GUI::Color::RED;          ///< 3,0,0  FF0000  last 10 s, OUT, discard
constexpr uint32_t kDoneTeal   = SDK::GUI::Color::TEAL;         ///< 0,2,2  00AAAA  done: yard done, finished; dividers
constexpr uint32_t kLens       = SDK::GUI::Color::TEAL_DARK;    ///< 0,1,1  005555  the wheel's selection (RunLVGL's)
constexpr uint32_t kAction     = SDK::GUI::Color::CHARTREUSE;   ///< 1,3,0  40C000  R1's action: the finish arc, the hold to end ring

// The names the Ui components use.
constexpr uint32_t kAccent     = kWarnAmber;   ///< the amber pill
constexpr uint32_t kOnAccent   = kOnColour;
constexpr uint32_t kRun        = kRunLime;
constexpr uint32_t kDone       = kDoneTeal;
} // namespace Palette

/// The type scale. All faces are 2 bpp Poppins; all but Big and Huge have
/// full ASCII. Big and Huge carry only the glyphs listed in
/// assets/gen_assets.py (for now RunLVGL's sets); the glyph test in
/// Tests/Host checks every string against the face it is drawn in.
enum class Type : uint8_t {
    Header,   ///< Regular 14, capitals, spaced: the name at the top of a screen
    Caption,  ///< Regular 16: small facts
    Body,     ///< Medium 18: secondary actions, list rows
    Choice,   ///< SemiBold 20: the answers to a question
    Action,   ///< SemiBold 25: the primary band
    Title,    ///< SemiBold 30: a screen's main words (see fitFont() for long ones)
    Big,      ///< SemiBold 40: one headline number
    Huge,     ///< SemiBold 60: the one number that matters mid-race
};

const lv_font_t* font(Type t);

/// Move @p label vertically so its text's baseline is at @p baselineY, in
/// whatever face it has. Titles set this way share one baseline whatever
/// their size, so the gap to the line below never changes.
void placeOnBaseline(lv_obj_t* label, const lv_font_t* f, int32_t baselineY);

/// The first of @p faces, largest first, in which @p text fits @p maxWidth on
/// one line; the last face if none does.
const lv_font_t* fitFont(const char* text, int32_t maxWidth, std::initializer_list<const lv_font_t*> faces);

/// A Title that fits @p maxWidth: SemiBold 30, else 25, else 20.
const lv_font_t* fitTitle(const char* text, int32_t maxWidth);

} // namespace Theme

#endif // THEME_HPP
