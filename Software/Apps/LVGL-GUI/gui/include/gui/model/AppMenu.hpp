/**
 ******************************************************************************
 * @file    AppMenu.hpp
 * @brief   Where each Run alerts menu was left, so it reopens there.
 *
 * From RunLVGL's menu map (Denys Saienko), cut down to the Run alerts menus:
 * BCKYRD's own screens keep their place in the screen itself.
 ******************************************************************************
 */

#ifndef APP_MENU_HPP
#define APP_MENU_HPP

#include <cstdint>

namespace App::MenuNav
{

/// The selected index of one menu. TMenu has ID_DEFAULT.
template<typename TMenu>
struct Position {
    uint16_t value = static_cast<uint16_t>(TMenu::ID_DEFAULT);

    void     set(uint16_t v) { value = v; }
    uint16_t get() const     { return value; }
    void     reset()         { value = static_cast<uint16_t>(TMenu::ID_DEFAULT); }
};

struct Root {
    enum Id { ID_DEFAULT = 0 };

    struct Settings {
        enum Id { ID_DEFAULT = 0 };

        /// Run alerts: Pace and Heart Rate, then the Back in Range toggle.
        struct RunAlerts {
            enum Id {
                ID_PACE = 0, ID_HEART_RATE, ID_BACK_IN,
                ID_COUNT, ID_DEFAULT = ID_PACE
            };

            struct Pace {
                enum Id { ID_FAST = 0, ID_SLOW, ID_COUNT, ID_DEFAULT = ID_FAST };
            };

            struct HeartRate {
                enum Id { ID_HIGH = 0, ID_LOW, ID_COUNT, ID_DEFAULT = ID_HIGH };
            };

            /// Too Fast / Too Slow: Off, or Pace (opens the picker).
            struct PaceLimit {
                enum Id { ID_OFF = 0, ID_PACE, ID_COUNT, ID_DEFAULT = ID_OFF };
            };
        };
    };
};

struct Nav {
    struct RunAlertsNav : Position<Root::Settings::RunAlerts> {
        Position<Root::Settings::RunAlerts::Pace>      pace;
        Position<Root::Settings::RunAlerts::HeartRate> hr;

        void resetChildren() { pace.reset(); hr.reset(); }
        void reset()         { Position<Root::Settings::RunAlerts>::reset(); resetChildren(); }
    };

    struct SettingsNav {
        RunAlertsNav runAlerts;
        void reset() { runAlerts.reset(); }
    };

    SettingsNav settings;

    void reset() { settings.reset(); }
};

} // namespace App::MenuNav

#endif // APP_MENU_HPP
