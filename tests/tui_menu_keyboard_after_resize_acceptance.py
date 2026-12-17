"""Run the actual compact-size guard and menu switch in one synthetic sequence."""
from pathlib import Path
import re
import subprocess
from tempfile import TemporaryDirectory
import unittest

ROOT = Path(__file__).resolve().parents[1]
HARNESS = r"""
#include <cassert>
#include "tui/TuiModel.hpp"
@LIMITS@
constexpr int ERR=-1, KEY_UP=259, KEY_DOWN=258, KEY_HOME=262,
              KEY_END=360, KEY_ENTER=343, KEY_RESIZE=410;
void dispatch(int LINES,int COLS,int key,std::size_t& selected,std::size_t& active) {
    bool discardArmed=false;
    @GUARD@
    (void)discardArmed;
    @MENU@
    default: break;
    }
}
int main() {
    for (int rowsShort: {0, 1}) {
        const int rows=kMinimumRows-rowsShort, cols=kMinimumColumns-(1-rowsShort);
        std::size_t selected=0, active=0;
        dispatch(kMinimumRows,kMinimumColumns,KEY_DOWN,selected,active);
        dispatch(kMinimumRows,kMinimumColumns,KEY_ENTER,selected,active);
        dispatch(kMinimumRows,kMinimumColumns,KEY_DOWN,selected,active);
        assert(selected==2 && active==1);
        dispatch(rows,cols,KEY_RESIZE,selected,active);
        dispatch(rows,cols,KEY_END,selected,active);
        dispatch(rows,cols,KEY_DOWN,selected,active);
        dispatch(rows,cols,KEY_ENTER,selected,active);
        assert(selected==2 && active==1);
        dispatch(kMinimumRows,kMinimumColumns,KEY_RESIZE,selected,active);
        assert(selected==2 && active==1);
        dispatch(kMinimumRows,kMinimumColumns,KEY_DOWN,selected,active);
        assert(selected==3 && active==1);
        dispatch(kMinimumRows,kMinimumColumns,KEY_ENTER,selected,active);
        assert(selected==3 && active==3);
    }
}
"""


class MenuAfterResize(unittest.TestCase):
    def test_hidden_menu_keys_do_not_change_selection_and_navigation_resumes(self):
        source = (ROOT / "src/tui/main.cpp").read_text(encoding="utf-8")
        limits = re.findall(r"constexpr int kMinimum(?:Rows|Columns) = \d+;", source)
        self.assertEqual(len(limits), 2)
        after_read = source.index("int key = getch();") + len("int key = getch();")
        guard_end = source.index("        if (key != ERR", after_read)
        menu = source.index("        switch (key) {\n        case KEY_UP:", guard_end)
        menu_end = source.index("        case KEY_LEFT:", menu)
        self.assertNotIn("case KEY_RESIZE:", source)
        code = (HARNESS.replace("@LIMITS@", "\n".join(limits))
                .replace("@GUARD@", source[after_read:guard_end])
                .replace("@MENU@", source[menu:menu_end]))
        with TemporaryDirectory() as tmp:
            fixture = Path(tmp) / "fixture.cpp"
            output = fixture.with_suffix("")
            fixture.write_text(code, encoding="utf-8")
            subprocess.run(
                ["c++", "-std=c++17", "-Wall", "-Wextra", "-Werror",
                 "-I", str(ROOT / "include"), str(fixture),
                 str(ROOT / "src/tui/TuiModel.cpp"), "-o", str(output)],
                check=True, timeout=30,
            )
            subprocess.run([str(output)], cwd=tmp, check=True, timeout=5)


if __name__ == "__main__":
    unittest.main()
