/**
 ******************************************************************************
 * @file    Commands.hpp
 * @brief   The messages between BCKYRD's service and its screens.
 *
 * Each must fit the kernel's 256-byte message block; the payload is kept
 * within 216 bytes so it fits the simulator too. Checked below.
 ******************************************************************************
 */

#ifndef COMMANDS_HPP
#define COMMANDS_HPP

#include <cstring>
#include <ctime>

#include "SDK/Messages/MessageBase.hpp"
#include "SDK/Messages/MessageTypes.hpp"
#include "SDK/Messages/CommandMessages.hpp"

#include "RaceTypes.hpp"
#include "Settings.hpp"
#include "Track.hpp"

// Force 4-byte alignment for all message structures
#pragma pack(push, 4)

namespace CustomMessage {

    // Kernel HR configuration: shared defaults used before the first kernel update
    static constexpr uint8_t kHrThresholdsCount                       = 6;
    static constexpr uint8_t kHrThresholdsDefault[kHrThresholdsCount] = { 95, 114, 133, 152, 171, 190 };

    // Service --> GUI
    constexpr SDK::MessageType::Type SETTINGS_UPDATE  = 0x00000001;
    constexpr SDK::MessageType::Type LOCAL_TIME       = 0x00000002;
    constexpr SDK::MessageType::Type BATTERY          = 0x00000003;
    constexpr SDK::MessageType::Type GPS_FIX          = 0x00000004;
    constexpr SDK::MessageType::Type ACCESSORY_STATUS = 0x00000012;
    constexpr SDK::MessageType::Type RUN_ALERT        = 0x00000019;
    constexpr SDK::MessageType::Type RACE_UPDATE      = 0x00000020;
    constexpr SDK::MessageType::Type RACE_SUMMARY     = 0x00000021;
    constexpr SDK::MessageType::Type LAP_PAGE         = 0x00000022;

    // GUI --> Service
    constexpr SDK::MessageType::Type SETTINGS_SAVE    = 0x0000000A;
    constexpr SDK::MessageType::Type RACE_START       = 0x00000030;
    constexpr SDK::MessageType::Type RACE_CLOSE_LAP   = 0x00000031;
    constexpr SDK::MessageType::Type RACE_UNDO        = 0x00000032;
    constexpr SDK::MessageType::Type RACE_END         = 0x00000033;
    constexpr SDK::MessageType::Type LAP_PAGE_REQUEST = 0x00000034;
    constexpr SDK::MessageType::Type RACE_STILL_IN    = 0x00000035;

    // -- Service --> GUI ----------------------------------------------------------

    struct SettingsUpd : public SDK::MessageBase {
        Settings settings;
        bool     unitsImperial;   ///< the watch's own units
        bool     timeFormat12h;   ///< true = 12-hour clock, false = 24-hour
        uint8_t  hrThresholds[kHrThresholdsCount];
        uint8_t  hrThresholdsCount;

        SettingsUpd()
            : SDK::MessageBase(SETTINGS_UPDATE)
            , settings{}
            , unitsImperial(false)
            , timeFormat12h(false)
            , hrThresholds{}
            , hrThresholdsCount(0)
        {}

        SettingsUpd(const Settings& settings, bool units, bool timeFormat12h,
                    const uint8_t (&thresholds)[kHrThresholdsCount], uint8_t thresholdCount)
            : SettingsUpd()
        {
            this->settings          = settings;
            this->unitsImperial     = units;
            this->timeFormat12h     = timeFormat12h;
            memcpy(this->hrThresholds, thresholds, sizeof(this->hrThresholds));
            this->hrThresholdsCount = thresholdCount;
        }
    };

    struct Time : public SDK::MessageBase {
        std::tm localTime;
        Time() : SDK::MessageBase(LOCAL_TIME), localTime{} {}
        explicit Time(std::tm localTime) : Time() { this->localTime = localTime; }
    };

    struct Battery : public SDK::MessageBase {
        uint8_t level;
        Battery() : SDK::MessageBase(BATTERY), level(0) {}
        explicit Battery(uint8_t level) : Battery() { this->level = level; }
    };

    struct GpsFix : public SDK::MessageBase {
        bool state;
        GpsFix() : SDK::MessageBase(GPS_FIX), state(false) {}
        explicit GpsFix(bool state) : GpsFix() { this->state = state; }
    };

    /// External-accessory link status, for the heart-rate icon of the Run
    /// alerts screens.
    struct AccessoryStatusUpd : public SDK::MessageBase {
        uint8_t state;     ///< SDK::Accessory::State
        char    name[24];  ///< device name (may be empty)
        AccessoryStatusUpd() : SDK::MessageBase(ACCESSORY_STATUS), state(0), name{} {}

        AccessoryStatusUpd(uint8_t state, const char* name) : AccessoryStatusUpd()
        {
            this->state = state;
            if (name) {
                strncpy(this->name, name, sizeof(this->name) - 1);
            }
        }
    };

    /**
     * A pace or heart-rate range alert, sent as it plays. @p value is the
     * smoothed pace in s/m for a pace alert, or the heart rate in bpm.
     */
    struct RunAlert : public SDK::MessageBase {
        uint8_t kind;   ///< Track::RunAlertKind
        float   value;

        RunAlert() : SDK::MessageBase(RUN_ALERT), kind(0), value(0.0f) {}
        RunAlert(Track::RunAlertKind kind, float value) : RunAlert()
        {
            this->kind  = static_cast<uint8_t>(kind);
            this->value = value;
        }
    };

    /**
     * The race, once a second while one is set up, and at once for anything
     * that happens (@p event). Without a race, @p active is false and the
     * rest is empty.
     */
    struct RaceUpdate : public SDK::MessageBase {
        Race::Live live;
        uint8_t    event;       ///< Race::Event
        uint8_t    countdown;   ///< Event::Countdown: seconds to the bell, 1 to 10
        bool       active;      ///< a race is set up (waiting or running)

        RaceUpdate() : SDK::MessageBase(RACE_UPDATE), live{}, event(0), countdown(0), active(false) {}
    };

    /// The race just ended (if any) and the last race, for Home.
    struct RaceSummary : public SDK::MessageBase {
        Race::Summary summary;
        Race::Summary lastRace;
        bool          hasLastRace;
        uint16_t      lastLaps;   ///< laps of the last race the lap list can show

        RaceSummary() : SDK::MessageBase(RACE_SUMMARY), summary{}, lastRace{}, hasLastRace(false), lastLaps(0) {}
    };

    /// One lap list page, in answer to LAP_PAGE_REQUEST.
    struct LapPage : public SDK::MessageBase {
        uint16_t   index;   ///< from 0
        uint16_t   count;   ///< pages in the list
        Race::Yard yard;

        LapPage() : SDK::MessageBase(LAP_PAGE), index(0), count(0), yard{} {}
    };

    // -- GUI --> Service ----------------------------------------------------------

    struct SettingsSave : public SDK::MessageBase {
        Settings settings;
        SettingsSave() : SDK::MessageBase(SETTINGS_SAVE), settings{} {}
        explicit SettingsSave(const Settings& settings) : SettingsSave() { this->settings = settings; }
    };

    /// Start a race: now, or at the next @p minuteOfDay (local time).
    struct RaceStart : public SDK::MessageBase {
        bool     now;
        uint16_t minuteOfDay;
        RaceStart() : SDK::MessageBase(RACE_START), now(true), minuteOfDay(0) {}
        RaceStart(bool now, uint16_t minuteOfDay) : RaceStart()
        {
            this->now         = now;
            this->minuteOfDay = minuteOfDay;
        }
    };

    /// R1 in RUN: the runner finished the lap.
    struct RaceCloseLap : public SDK::MessageBase {
        RaceCloseLap() : SDK::MessageBase(RACE_CLOSE_LAP) {}
    };

    /// R1 while the Undo shows.
    struct RaceUndo : public SDK::MessageBase {
        RaceUndo() : SDK::MessageBase(RACE_UNDO) {}
    };

    /// End the race (after hold to confirm): save it, or throw it away.
    struct RaceEnd : public SDK::MessageBase {
        bool discard;
        RaceEnd() : SDK::MessageBase(RACE_END), discard(false) {}
        explicit RaceEnd(bool discard) : RaceEnd() { this->discard = discard; }
    };

    /// "I'm still in" (after hold to confirm): the runner is OUT, but finished
    /// every lap since. They count, and the runner is official again.
    struct RaceStillIn : public SDK::MessageBase {
        RaceStillIn() : SDK::MessageBase(RACE_STILL_IN) {}
    };

    /// Lap list page @p index, from 0. LAP_PAGE answers.
    struct LapPageRequest : public SDK::MessageBase {
        uint16_t index;
        LapPageRequest() : SDK::MessageBase(LAP_PAGE_REQUEST), index(0) {}
        explicit LapPageRequest(uint16_t index) : LapPageRequest() { this->index = index; }
    };

    // The kernel's largest message block is 256 bytes; keep the payload
    // within 216 so it fits the simulator as well.
    static_assert(sizeof(SettingsUpd) <= 216, "SettingsUpd must fit a message block");
    static_assert(sizeof(SettingsSave) <= 216, "SettingsSave must fit a message block");
    static_assert(sizeof(RaceUpdate) <= 216, "RaceUpdate must fit a message block");
    static_assert(sizeof(RaceSummary) <= 216, "RaceSummary must fit a message block");
    static_assert(sizeof(LapPage) <= 216, "LapPage must fit a message block");
    static_assert(sizeof(RunAlert) <= 216, "RunAlert must fit a message block");
    static_assert(sizeof(Time) <= 216, "Time must fit a message block");

} // namespace CustomMessage

#pragma pack(pop)

#endif // COMMANDS_HPP
