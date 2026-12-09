/**
 ******************************************************************************
 * @file    SettingsSerializer.hpp
 * @brief   Saves and loads settings.json (with SafeFile, so a power cut
 *          mid-save keeps the last copy).
 *
 * @code{.json}
 * {
 *     "version":2,
 *     "phone_notif_en":true,
 *     "race":{
 *         "yard_min":60, "loop_m":6706, "lap_close":0, "gps":true,
 *         "vibration":true, "sound":true, "warnings":true,
 *         "imperial":false, "units_set":false
 *     },
 *     "run_alerts":{
 *         "pace_fast":0.0, "pace_slow":0.0, "hr_high":0, "hr_low":0,
 *         "back_in_tap":false
 *     }
 * }
 * @endcode
 *
 * Anything missing or out of range loads as its default.
 ******************************************************************************
 */

#ifndef SETTINGS_SERIALIZER_HPP
#define SETTINGS_SERIALIZER_HPP

#include <cstdint>

#include "SDK/Kernel/Kernel.hpp"

#include "Settings.hpp"

class SettingsSerializer {
public:
    SettingsSerializer(const SDK::Kernel& kernel, const char* pathToFile);

    bool save(const Settings& settings);
    bool load(Settings& settings);

private:
    const SDK::Kernel& mKernel;
    const char*        mPath;
};

#endif // SETTINGS_SERIALIZER_HPP
