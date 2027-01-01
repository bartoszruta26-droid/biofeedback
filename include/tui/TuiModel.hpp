#ifndef BIOFEEDBACK_TUI_MODEL_HPP
#define BIOFEEDBACK_TUI_MODEL_HPP
#include <cstddef>
#include <string>
#include <vector>
namespace tui {
enum class Screen { Dashboard = 0, Measurements, Patients, Training, Devices, Diagnostics, Settings };
struct ScreenInfo { Screen id; const char* title; const char* subtitle; };
class TuiModel {
public:
    static const std::vector<ScreenInfo>& screens();
    static std::size_t screenCount();
    static std::size_t clampSelection(int selection);
    static Screen screenAt(std::size_t index);
    static const ScreenInfo& info(Screen screen);
    static Screen next(Screen current);
    static Screen previous(Screen current);
    // ASCII hints fit the minimum 72-column terminal, starting in column 2.
    static constexpr const char* navigationHint() noexcept {
        return "GORA/DOL: wybor ENTER: otworz HOME/END: skrajne Q/Esc: zapis i wyjscie";
    }
    static constexpr const char* moduleHint(Screen screen) noexcept {
        switch (screen) {
        case Screen::Dashboard: return "Menu: > zaznaczony, * otwarty. Enter otwiera zaznaczony modul.";
        case Screen::Devices: return "LEWO/PRAWO: port C: polacz D: rozlacz/ponow R: skanuj";
        case Screen::Patients: return "LEWO/PRAWO: pacjent A: bez przypisania R: odswiez";
        case Screen::Training: return "S start/stop P pauza/wznow R ponow E cw. +/- cel [] ser ,. powt ;' odp";
        default: return "";
        }
    }
    // First visible item in a bounded window containing the selection.
    static std::size_t visibleWindowStart(std::size_t count, std::size_t capacity, std::size_t selected);
};
}
#endif
