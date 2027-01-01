#!/usr/bin/env python3
"""Exercise the actual Logger's configuration names and displayed levels."""
from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest

SOURCE = Path(__file__).resolve().parents[1] / "src/core/Logger.cpp"
FIXTURE = r"""
#include <cassert>
#include <cctype>
#include <clocale>
#include <string>
#include <utility>
enum class LogLevel { VERBOSE, DEBUG, INFO, WARNING, ERROR, CRITICAL };
struct Logger {
    std::string levelToString(LogLevel level) const;
    LogLevel stringToLevel(const std::string& value, LogLevel fallback) const;
};
@METHODS@
int main() {
    assert(std::setlocale(LC_CTYPE,"C"));
    Logger logger;
    const std::pair<LogLevel,const char*> expected[]={
        {LogLevel::VERBOSE,"VERBOSE"}, {LogLevel::DEBUG,"DEBUG"},
        {LogLevel::INFO,"INFO"}, {LogLevel::WARNING,"WARNING"},
        {LogLevel::ERROR,"ERROR"}, {LogLevel::CRITICAL,"CRITICAL"}
    };
    for(const auto& [level, name]: expected){
        assert(logger.levelToString(level)==name);
        std::string lower(name);
        for(char& c:lower)c=static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        for(const auto& [fallback, unused]:expected){
            assert(logger.stringToLevel(name,fallback)==level);
            assert(logger.stringToLevel(lower,fallback)==level);
        }
    }
    const std::pair<const char*,LogLevel> aliases[]={
        {"wArN",LogLevel::WARNING}, {"eRr",LogLevel::ERROR},
        {"cRiT",LogLevel::CRITICAL}, {"FaTaL",LogLevel::CRITICAL}
    };
    for(const auto& [alias,level]:aliases){
        assert(logger.stringToLevel(alias,LogLevel::DEBUG)==level);
        assert(logger.levelToString(logger.stringToLevel(alias,LogLevel::VERBOSE))==
               logger.levelToString(level));
    }
    for(const auto& [fallback, unused]:expected){
        for(const char* setting: {"", "fictional", "warnings", "not-a-level"})
            assert(logger.stringToLevel(setting,fallback)==fallback);
    }
    assert(logger.levelToString(static_cast<LogLevel>(99))=="UNKNOWN");
}
"""


class LoggerLevelNames(unittest.TestCase):
    def test_level_names_aliases_and_explicit_fallback(self):
        compiler = shutil.which("c++")
        if compiler is None:
            self.skipTest("C++17 compiler unavailable")
        source = SOURCE.read_text(encoding="utf-8")
        start = source.index("std::string Logger::levelToString(")
        end = source.index("std::string Logger::getTimestamp(", start)
        with tempfile.TemporaryDirectory() as work:
            folder = Path(work)
            fixture = folder / "fixture.cpp"
            binary = folder / "fixture"
            fixture.write_text(FIXTURE.replace("@METHODS@", source[start:end]), encoding="utf-8")
            subprocess.run([compiler, "-std=c++17", "-Wall", "-Wextra", "-Werror",
                            str(fixture), "-o", str(binary)], check=True, timeout=30)
            subprocess.run([str(binary)], cwd=work, check=True, timeout=5)


if __name__ == "__main__":
    unittest.main()
