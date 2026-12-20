#!/usr/bin/env python3
"""Exercise the actual measurement status rows with a synthetic drawText."""
from pathlib import Path
import subprocess
import tempfile

source = (Path(__file__).resolve().parents[1] / "src/tui/main.cpp").read_text()
start = source.index("        drawText(12, x + 2, dropped > 0")
end = source.index("        const int graphWidth", start)
code = """#include <cassert>
#include <cstdint>
#include <map>
#include <string>
using Rows = std::map<int, std::string>;
Rows rows(std::uint64_t dropped, std::string archiveMessage) {
    constexpr int width = 72, x = 0;
    Rows result;
    const auto drawText = [&](int row, int, std::string value, int = 0) {
        assert(result.emplace(row, value).second);
    };
""" + source[start:end] + """
    return result;
}
int main() {
    const std::string error = "Blad archiwizacji; dane w pamieci: test";
    const std::string history = "Historia sily [N], ostatnie probki:";
    const auto both = rows(2, error);
    assert(both.at(12).find("utracone probki 2") != std::string::npos);
    assert(both.count(13) && both.at(13) == error);
    assert(both.at(14) == history);
    const auto lossOnly = rows(2, "");
    assert(lossOnly.at(12).find("utracone probki 2") != std::string::npos);
    assert(lossOnly.at(13) == history && !lossOnly.count(14));
    const auto errorOnly = rows(0, error);
    assert(errorOnly.at(12) == error && errorOnly.at(13) == history);
    assert(!errorOnly.count(14));
}
"""
with tempfile.TemporaryDirectory() as tmp:
    path = Path(tmp)
    (path / "fixture.cpp").write_text(code)
    subprocess.run(["c++", "-std=c++17", str(path / "fixture.cpp"),
                    "-o", str(path / "fixture")], check=True, timeout=30)
    subprocess.run([str(path / "fixture")], check=True, timeout=10)
print("Three synthetic measurement layouts passed")
