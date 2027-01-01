"""Recheck the menu selection after refreshing a synthetic list; no device scan."""
from pathlib import Path
import os
import subprocess
import tempfile
import unittest


class TuiRefreshSelection(unittest.TestCase):
    def test_device_row_selection_keeps_identity_or_clears(self):
        source = (Path(__file__).resolve().parents[1] / "src/tui/main.cpp").read_text(encoding="utf-8")
        begin = source.index("        case 'r':\n        case 'R':")
        end = source.index("            } else if", begin)
        harness = r'''
#include <algorithm>
#include <cassert>
#include <string>
#include <vector>

namespace tui {enum class Screen {Devices};}

std::size_t refresh(int key, std::vector<std::string> ports, std::size_t selectedPort,
                    const std::vector<std::string>& replacement) {
    std::size_t active=static_cast<std::size_t>(tui::Screen::Devices);
    int reads=0;
    auto scanSerialPortCandidates=[&](){++reads;return replacement;};
    switch(key) {
''' + source[begin:end] + r'''
            }
            break;
    }
    assert(reads==1 && ports==replacement);
    return selectedPort;
}
int main() {
    for(int key : {'r','R'}) {
        assert(refresh(key,{"a","b"},1,{"b","a"})==0);
        assert(refresh(key,{"a","b"},1,{"a","new"})==2);
        assert(refresh(key,{"a","b"},1,{})==0);
        assert(refresh(key,{"a"},1,{"a","z"})==2);
    }
}
'''
        with tempfile.TemporaryDirectory(prefix="biofeedback-tui-list-refresh-") as folder:
            code = Path(folder) / "refresh.cpp"
            output = Path(folder) / "refresh"
            code.write_text(harness, encoding="utf-8")
            subprocess.run([os.environ.get("CXX", "c++"), "-std=c++17", "-Wall", "-Wextra",
                            "-Werror", code, "-o", output], check=True, timeout=45)
            subprocess.run([output], check=True, timeout=10)


if __name__ == "__main__":
    unittest.main()
