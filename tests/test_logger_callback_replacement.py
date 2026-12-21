"""Compile the Logger callback methods with isolated synthetic subscribers."""
from pathlib import Path
import re
import subprocess
import tempfile
import unittest


SOURCE = Path(__file__).resolve().parents[1] / "src/core/Logger.cpp"
HARNESS = r"""
#include <cassert>
#include <functional>
#include <iostream>
#include <map>
#include <mutex>
#include <stdexcept>
#include <string>
#include <vector>

enum class LogLevel { INFO };
using LogCallback = std::function<void(LogLevel, const std::string&, const std::string&)>;
struct Logger {
    std::mutex m_callbackMutex;
    std::map<std::string, LogCallback> m_callbacks;
    void registerCallback(const LogCallback&, const std::string&);
    bool unregisterCallback(const std::string&);
    void invokeCallbacks(LogLevel, const std::string&, const std::string&);
};
"""
CASES = r"""
int main() {
    Logger logger;
    std::vector<std::string> seen;
    const auto previous = [&](auto, const auto& text, const auto& timestamp) {
        assert(timestamp == "fixture time");
        seen.push_back("old:" + text);
    };
    const auto next = [&](auto, const auto& text, const auto& timestamp) {
        assert(timestamp == "fixture time");
        seen.push_back("new:" + text);
    };
    logger.registerCallback([&](auto, const auto&, const auto&) {
        logger.registerCallback(next, "c-destination");
        throw std::runtime_error("synthetic dispatcher error");
    }, "a-change");
    logger.registerCallback(previous, "c-destination");
    logger.invokeCallbacks(LogLevel::INFO, "first", "fixture time");
    assert((seen == std::vector<std::string>{"old:first"}));
    assert(logger.unregisterCallback("a-change"));
    logger.invokeCallbacks(LogLevel::INFO, "second", "fixture time");
    assert((seen == std::vector<std::string>{"old:first", "new:second"}));
    assert(logger.unregisterCallback("c-destination"));
    assert(!logger.unregisterCallback("c-destination"));
    logger.invokeCallbacks(LogLevel::INFO, "third", "fixture time");
    assert(seen.size() == 2);
}
"""


class LoggerCallbackReplacementTest(unittest.TestCase):
    def test_change_during_delivery_applies_only_to_next_message(self):
        source = SOURCE.read_text(encoding="utf-8")
        methods = []
        for name in ("registerCallback", "unregisterCallback", "invokeCallbacks"):
            match = re.search(r"^(?:bool|void) Logger::" + name + r"\([^\n]*\n.*?^}", source, re.M | re.S)
            self.assertIsNotNone(match, name)
            methods.append(match.group())
        with tempfile.TemporaryDirectory() as work:
            folder = Path(work)
            probe = folder / "test.cpp"
            output = folder / "test"
            probe.write_text("\n".join([HARNESS, *methods, CASES]), encoding="utf-8")
            built = subprocess.run(
                ["c++", "-std=c++17", "-Wall", "-Wextra", "-Werror", "-pthread", str(probe), "-o", str(output)],
                cwd=folder, capture_output=True, text=True, timeout=30,
            )
            self.assertEqual(built.returncode, 0, built.stderr)
            ran = subprocess.run(
                ["bash", "-c", 'ulimit -c 0; exec "$1"', "test", str(output)],
                cwd=folder, capture_output=True, text=True, timeout=5,
            )
            self.assertEqual(ran.returncode, 0, ran.stderr)


if __name__ == "__main__":
    unittest.main()
