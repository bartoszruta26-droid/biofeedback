"""Exercise compact TUI drawing and warning restoration with synthetic inputs."""
from pathlib import Path
import re
import subprocess
from tempfile import TemporaryDirectory
import unittest


ROOT = Path(__file__).resolve().parents[1]
HARNESS = r"""
#include <algorithm>
#include <cassert>
#include <string>
#include <utility>
#include <vector>
namespace sensor { struct SerialCommunication {}; }
struct LiveData {};
struct QStringList {};
namespace tui {
struct Screen { int id; std::string title; };
struct TuiModel {
    static std::vector<Screen> screens() { return {{0, "Fikcyjny modul"}}; }
    static std::string navigationHint() { return "NAV"; }
    static std::string moduleHint(int) { return "MODULE"; }
};
}
@MINIMUM@
int LINES, COLS;
constexpr int A_BOLD = 1, A_REVERSE = 2;
int COLOR_PAIR(int n) { return n << 4; }
void attron(int) {}
void attroff(int) {}
int mvhline(int, int, char, int) { return 0; }
int panels, modules, clears, frames;
std::vector<std::pair<int, std::string>> texts;
void erase() { ++clears; texts.clear(); }
void refresh() { ++frames; }
void drawText(int row, int, const std::string& value, int = -1) {
    texts.emplace_back(row, value);
}
void drawPanel(int, int, int, int, const char*) { ++panels; }
void drawModule(int, const sensor::SerialCommunication&, const std::vector<std::string>&,
                std::size_t, const LiveData&, const std::vector<std::string>&,
                const QStringList&, bool) { ++modules; }
@DRAW@

int main() {
    const std::string warning = "Fikcyjna informacja oczekujaca na zapis";
    auto frame = [&](const std::string& notice) {
        const int before = frames;
        draw(0, 0, {}, {}, 0, {}, {}, {}, false, notice);
        assert(frames == before + 1 && clears == frames);
    };
    for (const auto& size : {std::pair{25, 71}, std::pair{24, 72}}) {
        LINES = size.first;
        COLS = size.second;
        frame("");
        assert(texts.size() == 2 && texts[1].second.find("Q/Esc") != std::string::npos);
        frame(warning);
        assert(texts.size() == 3);
        assert(texts[2] == std::make_pair(2, std::string("Dane oczekuja. Powieksz terminal.")));
        assert(panels == 0 && modules == 0);
    }
    LINES = 25;
    COLS = 72;
    frame(warning);
    assert(panels == 1 && modules == 1);
    assert(texts.back() == std::make_pair(23, warning));
    frame("");
    assert(panels == 2 && modules == 2);
    assert(std::none_of(texts.begin(), texts.end(), [](const auto& item) { return item.first == 23; }));
}
"""


class TuiCompactWarningTest(unittest.TestCase):
    def test_compact_warning_returns_to_ordinary_footer_after_resize(self):
        main = (ROOT / "src/tui/main.cpp").read_text(encoding="utf-8")
        minimum = re.findall(r"^constexpr int kMinimum(?:Rows|Columns) = \d+;", main, re.M)
        self.assertEqual(len(minimum), 2)
        begin = main.index("void draw(std::size_t selected,")
        end = main.index("\n}\n", begin) + 2
        with TemporaryDirectory() as tmp:
            path = Path(tmp) / "draw.cpp"
            binary = path.with_suffix("")
            path.write_text(HARNESS.replace("@MINIMUM@", "\n".join(minimum))
                            .replace("@DRAW@", main[begin:end]), encoding="utf-8")
            subprocess.run(["c++", "-std=c++17", "-Wall", "-Wextra", "-Werror",
                            str(path), "-o", str(binary)], check=True, timeout=30)
            subprocess.run([str(binary)], check=True, cwd=tmp, timeout=5)


if __name__ == "__main__":
    unittest.main()
