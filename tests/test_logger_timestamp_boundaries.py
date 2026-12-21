"""Check diagnostic timestamps with a fixed clock; no real logs are read."""
import os
from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest

SOURCE = Path(__file__).resolve().parents[1] / "src/core/Logger.cpp"

HARNESS = r"""
#include <cassert>
#include <chrono>
#include <ctime>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <string>

std::chrono::system_clock::time_point fixed_now;
struct Logger { std::string getTimestamp() const; };
@FUNCTION@

int main() {
    // Midnight at the start of 2000-01-02 in UTC.
    constexpr long long midnight = 946771200000LL;
    for (long long offset : {-1000LL, -998LL, -1LL, 0LL, 3LL}) {
        fixed_now = std::chrono::system_clock::time_point(
            std::chrono::milliseconds(midnight + offset));
        std::cout << Logger{}.getTimestamp() << '\n';
    }
}
"""


@unittest.skipUnless(os.name == "posix" and shutil.which("c++"), "POSIX C++ toolchain required")
class LoggerTimestampTests(unittest.TestCase):
    def test_padding_and_midnight_in_two_fixed_time_zones(self):
        src = SOURCE.read_text(encoding="utf-8")
        start = src.index("std::string Logger::getTimestamp() const {")
        end = src.index("\nvoid Logger::checkRotation()", start)
        function = src[start:end]
        clock = "std::chrono::system_clock::now()"
        self.assertEqual(function.count(clock), 1)
        with tempfile.TemporaryDirectory() as work:
            path = Path(work) / "fixture.cpp"
            output = path.with_suffix("")
            path.write_text(HARNESS.replace("@FUNCTION@", function.replace(clock, "fixed_now")),
                            encoding="utf-8")
            subprocess.run(["c++", "-std=c++17", "-Wall", "-Wextra", "-Werror",
                            str(path), "-o", str(output)], check=True, timeout=30)
            cases = {
                "UTC0": ("2000-01-01 23:59:59", "2000-01-02 00:00:00"),
                "CET-1": ("2000-01-02 00:59:59", "2000-01-02 01:00:00"),
            }
            for zone, (before, after) in cases.items():
                with self.subTest(zone=zone):
                    result = subprocess.run([str(output)], capture_output=True, text=True,
                                            check=True, timeout=5,
                                            env={**os.environ, "TZ": zone, "LC_ALL": "C"})
                    self.assertEqual(result.stdout.splitlines(), [
                        before + ".000", before + ".002", before + ".999",
                        after + ".000", after + ".003",
                    ])
                    self.assertEqual(result.stderr, "")


if __name__ == "__main__":
    unittest.main()
