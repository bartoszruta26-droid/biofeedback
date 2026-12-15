"""Execute the TUI keyboard geometry guard on synthetic dimensions.

Run with python3 tests/tui_narrow_keyboard_acceptance.py and a C++17 compiler.
No terminal, hardware, session data, or real exit operations are used.
"""
import os
from pathlib import Path
import re
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]
source = (ROOT / "src/tui/main.cpp").read_text(encoding="utf-8")
constants = []
for name in ("kMinimumRows", "kMinimumColumns"):
    match = re.search(rf"constexpr int {name} = \d+;", source)
    if match is None:
        raise AssertionError(f"Missing terminal limit {name}")
    constants.append(match.group())
guard = re.search(r"int key = getch\(\);\s*(if \(LINES[^}]+\})", source)
if guard is None:
    raise AssertionError("Missing geometry guard before keyboard dispatch")

fixture = "\n".join(constants) + r"""
#include <cassert>
constexpr int ERR = -1;

struct Result {
    int key;
    bool discardArmed;
};
Result filtered(int LINES, int COLS, int key, bool discardArmed)
{
    GUARD_BODY
    return {key, discardArmed};
}
int main()
{
    const int keys[] = {'q', 'Q', 27, 'x', 'X', 'a', 'A', 10, 13, 259, ERR};
    for (int narrowRows = 0; narrowRows < 2; ++narrowRows) {
        for (int narrowColumns = 0; narrowColumns < 2; ++narrowColumns) {
            for (int armed = 0; armed < 2; ++armed) {
                for (const int key : keys) {
                    const bool narrow = narrowRows || narrowColumns;
                    const bool exitKey = key == 'q' || key == 'Q' || key == 27;
                    const auto result = filtered(kMinimumRows - narrowRows,
                                                 kMinimumColumns - narrowColumns,
                                                 key, armed != 0);
                    assert(result.key == (!narrow || exitKey ? key : ERR));
                    assert(result.discardArmed == (!narrow && armed != 0));
                }
            }
        }
    }
}
""".replace("GUARD_BODY", guard.group(1))

with tempfile.TemporaryDirectory(prefix="tui-keyboard-") as temp:
    work = Path(temp)
    code = work / "test.cpp"
    binary = work / "test"
    code.write_text(fixture, encoding="utf-8")
    subprocess.run(
        [os.environ.get("CXX", "c++"), "-std=c++17", str(code), "-o", str(binary)],
        check=True,
    )
    subprocess.run([str(binary)], check=True)
    print("88 synthetic keyboard/geometry cases passed.")
