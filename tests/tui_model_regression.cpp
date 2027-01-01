#include "tui/TuiModel.hpp"
#include "tui/RestCountdown.hpp"
#include "tui/LiveForcePresentation.hpp"
#include "tui/SingleLineText.hpp"
#include <array>
#include <limits>
#include <cstdlib>
#include <iostream>
#include <stdexcept>
#include <string>
#include <set>
namespace {
void expect(bool condition, const char* message) {
    if (!condition) throw std::runtime_error(message);
}
}
int main() {
    try {
        {
            biofeedback::measurement::MeasurementSample fractional;
            fractional.quality = biofeedback::measurement::Quality::Valid;
            fractional.unit = "kg";
            fractional.value = 0.25;
            const auto force = tui::forceInNewtons(fractional);
            expect(force.has_value() && *force > 2.45166 && *force < 2.45167,
                   "fractional synthetic reading must survive force conversion");
        }
        using tui::Screen; using tui::TuiModel;
        expect(TuiModel::screenCount() == 7, "TUI should expose seven modules");
        // Menu rows and their descriptions must stay distinguishable in a
        // narrow terminal and must not add hidden line breaks or controls.
        std::set<std::string> menuTitles;
        std::set<std::string> menuDescriptions;
        for (const auto& screen : TuiModel::screens()) {
            expect(screen.title && screen.subtitle, "menu labels must be present");
            const std::string title = screen.title;
            const std::string description = screen.subtitle;
            expect(!title.empty() && title == tui::singleLineText(title),
                   "each menu row has a single-line title");
            expect(!description.empty() && description == tui::singleLineText(description),
                   "each menu row has a single-line description");
            expect(menuTitles.insert(title).second, "menu titles identify distinct modules");
            expect(menuDescriptions.insert(description).second, "menu descriptions identify distinct modules");
        }
        const std::string selectionHint = TuiModel::navigationHint();
        expect(selectionHint.find("GORA/DOL: wybor") != std::string::npos,
               "global navigation must tell users how to move the highlighted row");
        expect(selectionHint.find("LEWO/PRAWO") == std::string::npos,
               "horizontal controls belong to modules, not the global menu");
        // A stale module identifier must not strand navigation outside the menu.
        const auto unknown = static_cast<Screen>(-1);
        expect(TuiModel::next(unknown) == Screen::Dashboard,
               "next from an unknown module should recover to dashboard");
        expect(TuiModel::previous(unknown) == Screen::Dashboard,
               "previous from an unknown module should recover to dashboard");
        bool unknownInfoRejected = false;
        try {
            (void)TuiModel::info(unknown);
        } catch (const std::out_of_range&) {
            unknownInfoRejected = true;
        }
        expect(unknownInfoRejected, "metadata lookup must not mislabel an unknown module");
        // Footer starts at column 2 of the minimum 72-column terminal.
        const std::string navigation = TuiModel::navigationHint();
        expect(navigation.size() <= 70 && navigation.find("HOME/END") != std::string::npos &&
               navigation.find("ENTER") != std::string::npos &&
               navigation.find("Q/Esc") != std::string::npos, "global navigation fits");
        // The width check is based on bytes; these hints must remain single-line ASCII.
        const auto printableHint = [](const std::string& hint) {
            for (const unsigned char ch : hint)
                if (ch < 32 || ch > 126) return false;
            return true;
        };
        expect(printableHint(navigation), "global hint contains a non-printing or non-ASCII byte");
        for (const auto& screen : TuiModel::screens()) {
            const std::string hint = TuiModel::moduleHint(screen.id);
            expect(hint.size() <= 70, "module shortcut hint fits minimum width");
            expect(printableHint(hint), "module hint contains a non-printing or non-ASCII byte");
            const bool hasHint = screen.id == Screen::Dashboard || screen.id == Screen::Devices ||
                                 screen.id == Screen::Patients || screen.id == Screen::Training;
            expect(hint.empty() != hasHint, "only dashboard and modules with special actions have a second hint");
        }
        const std::string dashboardHint = TuiModel::moduleHint(Screen::Dashboard);
        expect(dashboardHint.find("> zaznaczony") != std::string::npos &&
               dashboardHint.find("* otwarty") != std::string::npos &&
               dashboardHint.find("Enter otwiera zaznaczony modul") != std::string::npos,
               "dashboard explains the selection and open markers without color");
        const std::string trainingHint = TuiModel::moduleHint(Screen::Training);
        for (const char* token : {"S start/stop", "P pauza/wznow", "R ponow", "E cw.", "+/-", "[]", ",.", ";'"})
            expect(trainingHint.find(token) != std::string::npos, "training shortcut is visible");
        // Two independent rests must not share the paused remainder or reset state.
        {
            using namespace std::chrono_literals;
            const auto time = tui::RestCountdown::TimePoint{};
            tui::RestCountdown paused;
            tui::RestCountdown running;
            paused.start(3, time);
            paused.pause(time + 1500ms);
            running.start(5, time + 2s);
            running.update(time + 3s);
            expect(paused.remainingSeconds() == 2 && running.remainingSeconds() == 4,
                   "separate countdowns retain their own elapsed time");
            running.reset();
            paused.resume(time + 10s);
            paused.update(time + 10500ms);
            expect(paused.remainingSeconds() == 1 && running.remainingSeconds() == 0,
                   "reset one countdown without clearing the paused countdown");
        }
        const std::string patientHint = TuiModel::moduleHint(Screen::Patients);
        expect(patientHint.find("A: bez przypisania") != std::string::npos, "patient clearing hint");
        // The last fractional millisecond interval must not disappear during a pause.
        {
            using namespace std::chrono_literals;
            const auto time = tui::RestCountdown::TimePoint{};
            tui::RestCountdown lastTick;
            lastTick.start(1, time);
            lastTick.pause(time + 999ms);
            expect(lastTick.remainingSeconds() == 1, "last millisecond of a paused countdown remains visible");
            lastTick.resume(time + 4s);
            lastTick.update(time + 4s);
            expect(lastTick.remainingSeconds() == 1, "resume preserves the remaining millisecond");
            lastTick.update(time + 4001ms);
            expect(lastTick.remainingSeconds() == 0, "last millisecond expires exactly once");
        }
        const std::string deviceHint = TuiModel::moduleHint(Screen::Devices);
        expect(deviceHint.find("D: rozlacz/ponow") != std::string::npos, "device retry hint");
        expect(deviceHint.find("R: skanuj") != std::string::npos,
               "device R hint must describe scanning");
        expect(patientHint.find("R: odswiez") != std::string::npos,
               "patient R hint must describe refreshing the list");
        expect(navigation.find(" R:") == std::string::npos,
               "the global menu must not present R as a shared action");
        // UP/DOWN uses a clamped index: valid rows must not move at the boundaries.
        const auto last = static_cast<int>(TuiModel::screenCount()) - 1;
        for (int row = 0; row <= last; ++row) {
            expect(TuiModel::clampSelection(row) == static_cast<std::size_t>(row),
                   "an in-range highlighted row must be preserved");
        }
        expect(TuiModel::clampSelection(std::numeric_limits<int>::min()) == 0,
               "the lowest representable row clamps to the first module");
        expect(TuiModel::clampSelection(std::numeric_limits<int>::max()) == static_cast<std::size_t>(last),
               "the highest representable row clamps to the last module");
        expect(TuiModel::clampSelection(-10) == 0, "selection must clamp at first module");
        expect(TuiModel::clampSelection(100) == 6, "selection must clamp at last module");
        {
            using namespace std::chrono_literals;
            tui::RestCountdown atDeadline;
            const auto time = tui::RestCountdown::TimePoint{};
            atDeadline.start(2, time);
            atDeadline.pause(time + 2s);
            expect(atDeadline.remainingSeconds() == 0, "pause at expiration must settle elapsed time");
            atDeadline.resume(time + 4s);
            atDeadline.update(time + 4250ms);
            expect(atDeadline.remainingSeconds() == 0, "resume cannot restore time after pause at expiration");
        }
        expect(TuiModel::screenAt(0) == Screen::Dashboard, "dashboard should be first");
        expect(TuiModel::next(Screen::Settings) == Screen::Dashboard, "next should wrap");
        expect(TuiModel::previous(Screen::Dashboard) == Screen::Settings, "previous should wrap");
        for (const auto& module : TuiModel::screens()) {
            expect(TuiModel::previous(TuiModel::next(module.id)) == module.id,
                   "moving forward then backward must restore the module");
            expect(TuiModel::next(TuiModel::previous(module.id)) == module.id,
                   "moving backward then forward must restore the module");
        }
        // Every listed module must be reached once in either direction.
        constexpr std::array expected{
            Screen::Dashboard, Screen::Measurements, Screen::Patients,
            Screen::Training, Screen::Devices, Screen::Diagnostics, Screen::Settings
        };
        for (std::size_t index = 0; index < expected.size(); ++index) {
            const auto screen = expected[index];
            expect(TuiModel::screenAt(index) == screen, "menu index and screen must agree");
            expect(TuiModel::next(screen) == expected[(index + 1) % expected.size()],
                   "next must visit each module in menu order");
            expect(TuiModel::previous(screen) == expected[(index + expected.size() - 1) % expected.size()],
                   "previous must visit each module in reverse menu order");
        }
        expect(std::string(TuiModel::info(Screen::Devices).title) == "Urządzenia",
               "device screen title should be localized");
        expect(TuiModel::visibleWindowStart(0, 4, 0) == 0, "empty list");
        expect(TuiModel::visibleWindowStart(2, 4, 1) == 0, "short list");
        expect(TuiModel::visibleWindowStart(12, 4, 0) == 0, "first list page");
        expect(TuiModel::visibleWindowStart(12, 4, 7) == 4, "selected row remains visible");
        expect(TuiModel::visibleWindowStart(12, 4, 99) == 8, "clamp invalid selection");
        // Do not scroll while the selected row still fits in the original window.
        for (std::size_t selected = 0; selected < 4; ++selected)
            expect(TuiModel::visibleWindowStart(7, 4, selected) == 0,
                   "menu should not scroll before the selected row leaves the first window");
        expect(TuiModel::visibleWindowStart(7, 4, 4) == 1,
               "one step past the last visible row should scroll by one");
        expect(TuiModel::visibleWindowStart(7, 4, 5) == 2,
               "the next selected row should move the window by one more");
        for (std::size_t count = 1; count <= 32; ++count) {
            for (std::size_t capacity = 1; capacity <= 32; ++capacity) {
                for (std::size_t selected = 0; selected <= count + 1; ++selected) {
                    const auto first = TuiModel::visibleWindowStart(count, capacity, selected);
                    const auto clamped = selected < count ? selected : count - 1;
                    expect(first <= clamped && clamped - first < capacity, "window contains selection");
                    expect(first <= (count > capacity ? count - capacity : 0), "window stays bounded");
                }
            }
        }
        {
            biofeedback::measurement::MeasurementSample nearLimit;
            constexpr auto lastTick = std::numeric_limits<std::uint64_t>::max();
            constexpr auto timeout = static_cast<std::uint64_t>(sensor::protocol::DefaultTimeoutMs) * 1000000ULL;
            nearLimit.ingestMonotonicNs = lastTick - 1;
            expect(tui::isCurrentSample(nearLimit, true, lastTick), "fresh reading near clock limit");
            nearLimit.ingestMonotonicNs = lastTick - timeout - 1;
            expect(!tui::isCurrentSample(nearLimit, true, lastTick), "expired reading near clock limit");
            nearLimit.ingestMonotonicNs = lastTick;
            expect(!tui::isCurrentSample(nearLimit, true, lastTick - 1), "future reading near clock limit");
        }
        const auto maximum = std::numeric_limits<std::size_t>::max();
        expect(TuiModel::visibleWindowStart(maximum, 1, maximum) == maximum - 1,
               "maximum selection remains bounded");
        // No allocations: stress the arithmetic near the size_t boundary.
        expect(TuiModel::visibleWindowStart(maximum, maximum - 1, maximum - 2) == 0,
               "a wide viewport already contains the penultimate row");
        expect(TuiModel::visibleWindowStart(maximum, maximum - 1, maximum - 1) == 1,
               "a wide viewport shifts by one to retain the last row");
        expect(TuiModel::visibleWindowStart(12, 0, 7) == 0, "zero capacity");
        expect(tui::singleLineText("A\nB\rC\tD\x1b" "E") == "A B C D E", "control bytes cannot move cursor");
        {
            std::string asciiControls;
            for (int byte = 0; byte < 0x20; ++byte) {
                asciiControls.push_back(static_cast<char>(byte));
            }
            asciiControls.push_back(static_cast<char>(0x7f));
            expect(tui::singleLineText(asciiControls) == std::string(33, ' '),
                   "every ASCII control in a label becomes one space");
            const std::string printable = " ~ś";
            expect(tui::singleLineText(printable) == printable,
                   "space, tilde and printable UTF-8 stay intact");
        }
        expect(tui::singleLineText(std::string("A\0B", 3)) == "A B", "embedded NUL is neutralized");
        {
            biofeedback::measurement::MeasurementSample missing;
            missing.quality = biofeedback::measurement::Quality::Valid;
            missing.unit = "kg";
            missing.value = std::numeric_limits<double>::quiet_NaN();
            expect(!tui::forceInNewtons(missing), "a synthetic NaN must not appear as numeric zero");
        }
        expect(tui::singleLineText("Zażółć") == "Zażółć", "UTF-8 preserved");
        for (std::size_t count = 2; count <= 32; ++count) {
            for (std::size_t selected = 0; selected < count; ++selected) {
                for (std::size_t capacity = 1; capacity < count; ++capacity) {
                    const auto small = TuiModel::visibleWindowStart(count, capacity, selected);
                    const auto large = TuiModel::visibleWindowStart(count, capacity + 1, selected);
                    expect(large <= small && large + capacity + 1 >= small + capacity,
                           "one additional visible row must not hide an already visible row");
                }
            }
        }
        for (const auto& module : TuiModel::screens()) {
            const auto& shown = TuiModel::info(module.id);
            expect(shown.id == module.id, "active panel metadata must match its module");
            expect(shown.title && *shown.title && shown.subtitle && *shown.subtitle,
                   "every menu destination needs a visible title and summary");
            // The renderer passes 18 bytes to ncurses, including both two-byte markers.
            const std::string fullyMarkedRow = std::string("> * ") + shown.title;
            expect(fullyMarkedRow.size() <= 18,
                   "a marked TUI menu title must fit without byte truncation");
            for (const auto& other : TuiModel::screens()) {
                if (other.id == module.id) continue;
                expect(other.title && std::string(shown.title) != other.title,
                       "different modules must not share a menu label");
            }
        }
        using namespace std::chrono_literals;
        // A new positive duration replaces a paused timer rather than resuming it.
        {
            tui::RestCountdown replacement;
            const auto time = tui::RestCountdown::TimePoint{};
            replacement.start(6, time);
            replacement.pause(time + 1250ms);
            expect(replacement.remainingSeconds() == 5, "old remainder is paused");
            replacement.start(2, time + 10s);
            expect(replacement.remainingSeconds() == 2, "fresh start replaces paused remainder");
            replacement.update(time + 11999ms);
            expect(replacement.remainingSeconds() == 1, "fresh start is running before exact expiry");
            replacement.update(time + 12s);
            expect(replacement.remainingSeconds() == 0, "fresh interval expires independently of prior pause");
        }
        tui::RestCountdown rest;
        const auto origin = tui::RestCountdown::TimePoint{};
        // A nonpositive restart must not leave an earlier pause in effect.
        for (const int emptyDuration : {0, -1}) {
            tui::RestCountdown replacement;
            replacement.start(5, origin);
            replacement.pause(origin + 1s);
            expect(replacement.remainingSeconds() == 4, "test starts with a paused countdown");
            replacement.start(emptyDuration, origin + 2s);
            expect(replacement.remainingSeconds() == 0, "nonpositive restart clears paused countdown");
            replacement.resume(origin + 3s);
            replacement.update(origin + 4s);
            expect(replacement.remainingSeconds() == 0, "old countdown cannot resume after empty restart");
        }
        rest.start(3, origin);
        rest.update(origin + 750ms);
        expect(rest.remainingSeconds() == 3, "partial second rounds up");
        {
            tui::RestCountdown restarted;
            restarted.start(5, origin + 60s);
            restarted.update(origin + 61250ms);
            restarted.start(3, origin + 61500ms);
            restarted.update(origin + 62250ms);
            expect(restarted.remainingSeconds() == 3, "restart uses the new monotonic origin");
            restarted.update(origin + 64499ms);
            expect(restarted.remainingSeconds() == 1, "restart has not expired before its new deadline");
            restarted.update(origin + 64500ms);
            expect(restarted.remainingSeconds() == 0, "restart expires at its new deadline");
        }
        rest.pause(origin + 1250ms);
        expect(rest.remainingSeconds() == 2, "pause retains partial second");
        rest.update(origin + 10s);
        expect(rest.remainingSeconds() == 2, "paused time does not count");
        rest.resume(origin + 10s);
        rest.resume(origin + 10500ms);
        rest.update(origin + 11s);
        expect(rest.remainingSeconds() == 1, "repeated resume preserves elapsed running time");
        rest.update(origin + 11750ms);
        expect(rest.remainingSeconds() == 0, "countdown expires at original deadline");
        rest.resume(origin + 20s);
        rest.update(origin + 21s);
        expect(rest.remainingSeconds() == 0, "resume cannot restart expired countdown");
        // A stale timer update must not shift the countdown's last valid tick.
        rest.start(3, origin + 40s);
        rest.update(origin + 41s);
        rest.update(origin + 41s);
        rest.update(origin + 40500ms);
        expect(rest.remainingSeconds() == 2, "stale or duplicate ticks keep the displayed time");
        rest.update(origin + 42s);
        expect(rest.remainingSeconds() == 1, "next tick resumes from the most recent valid timestamp");

        biofeedback::measurement::MeasurementSample sample;
        sample.quality = biofeedback::measurement::Quality::Valid;
        sample.unit = "kg";
        sample.value = 2.0;
        // A transport can be connected before it has a timestamped reading.
        sample.ingestMonotonicNs = 0;
        expect(!tui::isCurrentSample(sample, true, 1ULL), "missing timestamp cannot make a sample current");
        sample.ingestMonotonicNs = 1000000000ULL;
        expect(tui::forceInNewtons(sample).value() == 19.6133, "kg force conversion");
        expect(tui::isCurrentSample(sample, true, 2000000000ULL), "timeout boundary");
        expect(!tui::isCurrentSample(sample, true, 2000000001ULL), "expired reading");
        expect(!tui::isCurrentSample(sample, false, 1000000000ULL), "disconnected reading");
        expect(!tui::isCurrentSample(sample, true, 1ULL), "future timestamp rejected");
        // Zero is a present reading, unlike an absent conversion result.
        {
            biofeedback::measurement::MeasurementSample zero;
            zero.quality = biofeedback::measurement::Quality::Valid;
            zero.unit = "kg";
            zero.value = 0.0;
            const auto result = tui::forceInNewtons(zero);
            expect(result.has_value() && *result == 0.0, "measurement zero is present");
        }
        sample.unit = "N";
        expect(!tui::forceInNewtons(sample), "unexpected unit rejected");
        sample.unit = "kg";
        sample.value = -1;
        expect(!tui::forceInNewtons(sample), "negative force rejected");
        {
            biofeedback::measurement::MeasurementSample huge;
            huge.quality = biofeedback::measurement::Quality::Valid;
            huge.unit = "kg";
            huge.value = std::numeric_limits<double>::max();
            expect(!tui::forceInNewtons(huge), "nonfinite conversion output is rejected");
            huge.value = std::numeric_limits<double>::max() / 16.0;
            const auto stillFinite = tui::forceInNewtons(huge);
            expect(stillFinite.has_value() && *stillFinite > huge.value,
                   "large but finite conversion is represented");
        }
        sample.value = std::numeric_limits<double>::infinity();
        expect(!tui::forceInNewtons(sample), "nonfinite force rejected");
        sample.value = 2.0;
        sample.quality = biofeedback::measurement::Quality::SensorRejected;
        expect(!tui::forceInNewtons(sample), "rejected sample cannot become a numeric force");
        sample.quality = biofeedback::measurement::Quality::Valid;
        expect(tui::forceInNewtons(sample).value() == 19.6133,
               "valid quality with identical synthetic value still converts");
        rest.reset();
        expect(rest.remainingSeconds() == 0, "reset clears countdown");
        // Pressing pause again must not consume any of the paused interval.
        {
            tui::RestCountdown rest;
            rest.start(3, origin);
            rest.pause(origin + 1500ms);
            rest.pause(origin + 10s);
            expect(rest.remainingSeconds() == 2, "second pause retains the fractional remainder");
            rest.resume(origin + 20s);
            rest.update(origin + 21499ms);
            expect(rest.remainingSeconds() == 1, "second pause does not shift resumed deadline");
            rest.update(origin + 21500ms);
            expect(rest.remainingSeconds() == 0, "resumed countdown expires at exact remainder");
        }
        // Clearing a timer must discard remaining time even before expiry.
        for (bool paused : {false, true}) {
            rest.start(4, origin + 30s);
            if (paused) rest.pause(origin + 31s);
            else rest.update(origin + 31s);
            expect(rest.remainingSeconds() == 3, "reset fixture starts with nonzero time");
            rest.reset();
            rest.resume(origin + 32s);
            rest.update(origin + 33s);
            expect(rest.remainingSeconds() == 0, "reset timer cannot resume a previous countdown");
        }
        for (const auto index : {TuiModel::screenCount(), maximum}) {
            bool outOfRange = false;
            try {
                static_cast<void>(TuiModel::screenAt(index));
            } catch (const std::out_of_range&) {
                outOfRange = true;
            }
            expect(outOfRange, "unlisted menu index must not open a module");
        }
        std::cout << "OK: tui_model_regression\n";
        return EXIT_SUCCESS;
    } catch (const std::exception& error) {
        std::cerr << "FAIL: " << error.what() << '\n';
        return EXIT_FAILURE;
    }
}
