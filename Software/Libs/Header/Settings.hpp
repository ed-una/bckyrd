/**
 ******************************************************************************
 * @file    Settings.hpp
 * @brief   BCKYRD's settings, as saved in settings.json: the race settings
 *          (Race::Setup) and Run alerts (pace and heart rate).
 ******************************************************************************
 */

#ifndef SETTINGS_HPP
#define SETTINGS_HPP

#include <cstdint>

#include "RaceTypes.hpp"

struct Settings {
    /// 2: BCKYRD's own (1 was RunLVGL's).
    static constexpr uint8_t kVersion = 2;

    /**
     * @struct RunAlerts
     * @brief Settings > Run alerts: the pace and heart-rate range alerts, in
     *        RUN only. See RunAlerts.hpp.
     *
     * Pace is kept in s/km whatever the units setting. A pace or heart-rate
     * limit of 0 is Off. The ranges below are what the settings file accepts;
     * outside them a limit loads as Off.
     */
    struct RunAlerts {
        static constexpr float    kPaceMinSecPerKm = 60.0f;
        static constexpr float    kPaceMaxSecPerKm = 1800.0f;
        static constexpr uint8_t  kHrMinBpm        = 30;
        static constexpr uint8_t  kHrMaxBpm        = 240;

        float    paceFastSecPerKm = 0.0f;   ///< Too Fast: alert at a quicker pace, s/km. 0 - Off
        float    paceSlowSecPerKm = 0.0f;   ///< Too Slow: alert at a slower pace, s/km. 0 - Off
        uint8_t  hrHighBpm        = 0;      ///< HR High, bpm. 0 - Off
        uint8_t  hrLowBpm         = 0;      ///< HR Low, bpm. 0 - Off
        bool     backInTap        = false;  ///< A vibration tap on coming back in range (pace and HR).
    };

    uint32_t    version      = kVersion;
    bool        phoneNotifEn = true;   ///< Phone notifications while the app runs.
    Race::Setup race {};               ///< The race settings.
    RunAlerts   runAlerts {};
};

#endif // SETTINGS_HPP
