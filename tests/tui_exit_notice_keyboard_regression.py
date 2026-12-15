"""Verify the exit warning's key classification, without running any exit operation."""
import os
from pathlib import Path
import subprocess
import tempfile


root = Path(__file__).resolve().parents[1]
source = (root / "src/tui/main.cpp").read_text(encoding="utf-8")
loop = source.index("        int key = getch();")
start = source.index("        if (key != ERR", loop)
end = source.index("        switch (key)", start)
guard = source[start:end]

fixture = r'''
#include <iostream>
#include <string>
constexpr int ERR = -1;
bool retains(int key, bool pending, bool armed, bool expectedKeep) {
    bool exitPending = pending, discardArmed = armed;
    std::string exitWarning = "Synthetic notice";
''' + guard + r'''
    return (exitPending == (pending && expectedKeep))
        && (discardArmed == (armed && expectedKeep))
        && (exitWarning == (expectedKeep ? "Synthetic notice" : ""));
}
int main() {
    int checks = 0;
    for (bool pending : {false, true}) for (bool armed : {false, true}) {
        for (int key : {ERR, static_cast<int>('x'), static_cast<int>('X'),
                        static_cast<int>('q'), static_cast<int>('Q'), 27}) {
            if (!retains(key, pending, armed, true)) return 1;
            ++checks;
        }
        for (int key : {9, 10, 13, 32, 127, 259, 260, 338}) {
            if (!retains(key, pending, armed, false)) return 2;
            ++checks;
        }
    }
    std::cout << checks << " isolated warning/keyboard cases passed\n";
}
'''


def main():
    with tempfile.TemporaryDirectory(prefix="biofeedback-tui-notice-") as work:
        source_path = Path(work) / "notice.cpp"
        binary = Path(work) / "notice"
        source_path.write_text(fixture, encoding="utf-8")
        subprocess.run(
            [os.environ.get("CXX", "c++"), "-std=c++17", "-Wall", "-Wextra",
             "-Werror", str(source_path), "-o", str(binary)], check=True, timeout=60,
        )
        subprocess.run([str(binary)], check=True, timeout=5)


if __name__ == "__main__":
    main()
