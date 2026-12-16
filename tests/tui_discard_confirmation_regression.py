"""Execute the local discard-confirmation state transitions on synthetic keys."""
import os
from pathlib import Path
import re
import subprocess
import tempfile


def main():
    root = Path(__file__).resolve().parents[1]
    source = (root / "src/tui/main.cpp").read_text(encoding="utf-8")
    limits = []
    for name in ("kMinimumRows", "kMinimumColumns"):
        limits.append(re.search(rf"constexpr int {name} = \d+;", source).group())
    loop = source.index("        int key = getch();")
    guard = source[source.index("\n", loop):source.index("        switch (key)", loop)]
    discard = source[source.index("        case 'x':", loop):source.index("        default:", source.index("        case 'x':", loop))]
    fixture = "\n".join(limits) + r'''
#include <cassert>
#include <string>
constexpr int ERR = -1;
struct State {bool exitPending, discardArmed, forcedExit, running; std::string exitWarning;};
void step(State& state, int key, int LINES, int COLS) {
    auto& [exitPending, discardArmed, forcedExit, running, exitWarning] = state;
    GUARDS
    switch (key) { DISCARD default: break; }
}
void normal(State& state, int key) {step(state,key,kMinimumRows,kMinimumColumns);}
int main() {
    State idle{false,false,false,true,""};
    normal(idle,'x'); normal(idle,'X');
    assert(idle.running && !idle.discardArmed && !idle.forcedExit);
    State paired{true,false,false,true,"checkpoint"};
    normal(paired,'x');
    assert(paired.running && paired.discardArmed && !paired.forcedExit);
    normal(paired,'X'); assert(!paired.running && paired.forcedExit);
    State delayed{true,false,false,true,"checkpoint"};
    normal(delayed,'X'); normal(delayed,ERR);
    assert(delayed.running && delayed.discardArmed);
    normal(delayed,'x'); assert(!delayed.running && delayed.forcedExit);
    State canceled{true,false,false,true,"checkpoint"};
    normal(canceled,'x'); normal(canceled,9); normal(canceled,'x');
    assert(canceled.running && !canceled.discardArmed && !canceled.exitPending);
    for (bool shrinkRows : {true,false}) {
        State resized{true,false,false,true,"checkpoint"};
        normal(resized,'x');
        step(resized,'x',kMinimumRows-shrinkRows,kMinimumColumns-!shrinkRows);
        assert(resized.running && resized.exitPending && !resized.discardArmed);
        normal(resized,'X'); assert(resized.running && resized.discardArmed);
        normal(resized,'x'); assert(!resized.running && resized.forcedExit);
    }
}
'''.replace("GUARDS", guard).replace("DISCARD", discard)
    with tempfile.TemporaryDirectory(prefix="biofeedback-tui-discard-") as work:
        source_path = Path(work) / "fixture.cpp"
        binary = Path(work) / "fixture"
        source_path.write_text(fixture, encoding="utf-8")
        subprocess.run([os.environ.get("CXX", "c++"), "-std=c++17", "-Wall",
                        "-Wextra", "-Werror", str(source_path), "-o", str(binary)],
                       check=True, timeout=60)
        subprocess.run([str(binary)], check=True, timeout=5)
        print("6 synthetic confirmation sequences passed.")


if __name__ == "__main__":
    main()
