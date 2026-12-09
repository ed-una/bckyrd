/**
 ******************************************************************************
 * @file    Track.hpp
 * @brief   The kind of a Run alert (pace or heart rate), shared by the
 *          service and the screens.
 ******************************************************************************
 */

#ifndef TRACK_HPP
#define TRACK_HPP

#include <cstdint>

namespace Track {

/**
 * @brief Which range alert played; see CustomMessage::RunAlert.
 */
enum class RunAlertKind : uint8_t {
    PACE_FAST = 0,  ///< Quicker than the Too Fast pace
    PACE_SLOW,      ///< Slower than the Too Slow pace
    HR_HIGH,        ///< Above HR High
    HR_LOW          ///< Below HR Low
};

} // namespace Track

#endif // TRACK_HPP
