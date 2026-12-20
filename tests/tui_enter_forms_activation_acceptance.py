"""Check keypad Enter, LF, and CR against the actual menu activation branch."""
import curses
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory
import unittest

ROOT = Path(__file__).resolve().parents[1]
HARNESS = r"""
#include <cassert>
#include <initializer_list>
#include "tui/TuiModel.hpp"
@KEYS@

int main() {
    for (int activation : {KEY_ENTER, 10, 13}) {
        std::size_t active=0, selected=0;
        auto dispatch = [&](int key) {
@ACTIVATION@
                default: break;
            }
        };
        dispatch(KEY_DOWN);
        dispatch(KEY_DOWN);
        assert(selected==2 && active==0);
        dispatch(activation);
        assert(selected==2 && active==2);
        dispatch(KEY_UP);
        assert(selected==1 && active==2);
        dispatch(activation);
        assert(selected==1 && active==1);

        const auto last = tui::TuiModel::screenCount() - 1;
        // Repeated arrows at either edge keep both selection and open panel stable.
        dispatch(KEY_END);
        assert(selected==last && active==1);
        for (int repeat=0; repeat<3; ++repeat) dispatch(KEY_DOWN);
        assert(selected==last && active==1);
        dispatch(activation);
        assert(selected==last && active==last);
        dispatch(KEY_HOME);
        assert(selected==0 && active==last);
        for (int repeat=0; repeat<3; ++repeat) dispatch(KEY_UP);
        assert(selected==0 && active==last);
        dispatch(activation);
        assert(selected==0 && active==0);
    }
}
"""


class TuiEnterFormsTest(unittest.TestCase):
    def test_keypad_enter_lf_and_cr_activate_the_selected_menu_item(self):
        source = (ROOT / "src/tui/main.cpp").read_text(encoding="utf-8")
        start = source.index("        switch (key) {\n        case KEY_UP:")
        end = source.index("        case KEY_LEFT:", start)
        codes = ("KEY_UP", "KEY_DOWN", "KEY_HOME", "KEY_END", "KEY_ENTER")
        defines = "\n".join(f"#define {name} {getattr(curses, name)}" for name in codes)
        with TemporaryDirectory() as directory:
            work = Path(directory)
            fixture, binary = work / "enter.cpp", work / "enter"
            fixture.write_text(HARNESS.replace("@KEYS@", defines)
                               .replace("@ACTIVATION@", source[start:end]), encoding="utf-8")
            subprocess.run(["c++", "-std=c++17", "-Wall", "-Wextra", "-Werror",
                            "-I", str(ROOT / "include"), fixture,
                            ROOT / "src/tui/TuiModel.cpp", "-o", binary],
                           cwd=work, check=True, timeout=30)
            subprocess.run([binary], cwd=work, check=True, timeout=5)


if __name__ == "__main__":
    unittest.main()
