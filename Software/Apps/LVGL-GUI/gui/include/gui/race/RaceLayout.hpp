/**
 ******************************************************************************
 * @file    RaceLayout.hpp
 * @brief   The widths the race screens give their text, shared with the
 *          host glyph test so it measures each string in the box it gets.
 *
 * No LVGL here. The face of each box is named beside it; the test uses the
 * same face.
 ******************************************************************************
 */

#ifndef RACE_LAYOUT_HPP
#define RACE_LAYOUT_HPP

#include <cstdint>

namespace RaceLayout
{

// Everywhere
constexpr int32_t kHeaderW   = 140;   ///< Header (Regular 14, spaced capitals), Ui::Header
constexpr int32_t kLensW     = 196;   ///< Title (SemiBold 30), the wheel's selected item
constexpr int32_t kTipW      = 180;   ///< Body (Medium 18), the line under it
constexpr int32_t kLineW     = 176;   ///< Caption (Regular 16), Home's two lines
/// Caption, the setup line (Home, New race, the timed start). On its row near
/// the top the hint arcs reach in to x 35 and from x 206: 156 px centred keeps
/// about 7 px clear of each.
constexpr int32_t kSetupLineW = 156;

// Start time picker: the time in Huge and "AM"/"PM" in Choice, together.
// At y 94 to 138 the screen is about 234 px across.
constexpr int32_t kPickerW   = 216;

// RUN and REST
constexpr int32_t kHeroW     = 184;   ///< Huge (SemiBold 60): the time left
constexpr int32_t kYardPillW = 112;   ///< Choice (SemiBold 20), black on the phase colour: "LAP 125"
constexpr int32_t kCellW     = 84;    ///< a grid cell: label Header, value Action (SemiBold 25)
constexpr int32_t kSmallCellW = 66;   ///< REST's bottom grid cells: label Header, value Choice
constexpr int32_t kTotalW    = 128;   ///< RUN's bottom cell: "TOTAL" in Header; the number in Action (Choice past 999.99), the unit in Body
constexpr int32_t kTotalGap  = 5;     ///< between the total's number and its unit
constexpr int32_t kUndoPillW = 120;   ///< Choice, "Undo 8 s"
/// Header, the battery under the bottom row ("100%"), y 200 to 216. The ring
/// (radius 101) leaves about 74 px there.
constexpr int32_t kBatteryY  = 200;
constexpr int32_t kBatteryW  = 60;

// Moments
constexpr int32_t kMomentHeroW = 200; ///< Huge
constexpr int32_t kMomentSubW  = 190; ///< Choice
constexpr int32_t kMomentLineW = 170; ///< Body
constexpr int32_t kMomentMidW  = 196; ///< Body, a line in the middle band (y 90 to 150), where the circle is widest
constexpr int32_t kOutChoiceW  = 196; ///< Body, the OUT screen's choices
/// Charge in this rest: two Title lines (kMomentSubW), the battery in Body
/// (kMomentLineW), and on the red one three Caption lines from y kChargeNoteY,
/// kChargeNotePitch apart, each inside the hint arcs (about 104 px from the
/// centre) at its height.
constexpr int32_t kChargeNoteW     = 176;
constexpr int32_t kChargeNoteY     = 140;
constexpr int32_t kChargeNotePitch = 20;

// Lap list and summary
constexpr int32_t kLapRowHalf = 92;   ///< a lap page row: name in Body, value in Choice, at most 184 wide
constexpr int32_t kStatusPillMaxW = 208; ///< Choice, FINISHED / OUT AT LAP 126: the pill is the text plus kPillPad
constexpr int32_t kPillPad   = 28;    ///< a pill's rounded ends, both together
constexpr int32_t kSumCellW   = 92;   ///< summary row 1: label Header, value Choice (Caption past 99 hours)
constexpr int32_t kSumSmallW  = 52;   ///< summary row 2: label Header, value Caption

} // namespace RaceLayout

#endif // RACE_LAYOUT_HPP
