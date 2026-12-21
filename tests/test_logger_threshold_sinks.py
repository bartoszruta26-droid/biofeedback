#!/usr/bin/env python3
"""Offline coverage of Logger's threshold before formatting or sink delivery."""
from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest

SOURCE = Path(__file__).resolve().parents[1] / "src/core/Logger.cpp"
PRELUDE = r"""
#include <atomic>
#include <cassert>
#include <fstream>
#include <iostream>
#include <mutex>
#include <string>
#include <vector>
enum class LogLevel { VERBOSE, DEBUG, INFO, WARNING, ERROR, CRITICAL };
struct Counters {
    std::atomic<int> verboseCount{0}, debugCount{0}, infoCount{0},
        warningCount{0}, errorCount{0}, criticalCount{0},
        totalMessages{0}, writeErrors{0};
};
struct Logger {
    std::mutex m_mutex;
    LogLevel m_minLevel{LogLevel::INFO};
    Counters m_statistics;
    std::ofstream m_logFile;
    bool m_initialized{true}, m_consoleOutput{false};
    int formats{0}, rotations{0};
    std::vector<LogLevel> callbackLevels;
    std::string getTimestamp() { ++formats; return "fictional timestamp"; }
    std::string levelToString(LogLevel level) {
        return std::to_string(static_cast<int>(level));
    }
    void checkRotation() { ++rotations; }
    void invokeCallbacks(LogLevel level, const std::string&, const std::string&) {
        callbackLevels.push_back(level);
    }
    void log(LogLevel, const std::string&);
};
"""
ACCEPTANCE = r"""
#include <iterator>
int main() {
    for (int threshold=0; threshold<6; ++threshold) {
        Logger logger;
        logger.m_minLevel=static_cast<LogLevel>(threshold);
        std::string file="synthetic-"+std::to_string(threshold)+".log";
        logger.m_logFile.open(file);
        assert(logger.m_logFile.good());
        for (int level=0; level<6; ++level) {
            logger.log(static_cast<LogLevel>(level),"fixture-level-"+std::to_string(level));
        }
        logger.m_logFile.close();
        const int expected=6-threshold;
        assert(logger.formats==expected);
        assert(logger.rotations==expected);
        assert(logger.m_statistics.totalMessages==expected);
        assert(logger.m_statistics.writeErrors==0);
        const int counts[]={
            logger.m_statistics.verboseCount, logger.m_statistics.debugCount,
            logger.m_statistics.infoCount, logger.m_statistics.warningCount,
            logger.m_statistics.errorCount, logger.m_statistics.criticalCount
        };
        std::string expectedFile;
        std::vector<LogLevel> expectedCallbacks;
        for (int level=0; level<6; ++level) {
            assert(counts[level]==(level>=threshold ? 1 : 0));
            if (level>=threshold) {
                expectedCallbacks.push_back(static_cast<LogLevel>(level));
                expectedFile+="[fictional timestamp] ["+std::to_string(level)+
                    "] fixture-level-"+std::to_string(level)+"\n";
            }
        }
        assert(logger.callbackLevels==expectedCallbacks);
        std::ifstream input(file);
        std::string actual((std::istreambuf_iterator<char>(input)),{});
        assert(actual==expectedFile);
    }
}
"""


class LoggerThreshold(unittest.TestCase):
    def test_exact_threshold_is_inclusive_for_file_and_callbacks(self):
        compiler = shutil.which("g++")
        if not compiler:
            self.skipTest("C++17 compiler unavailable")
        source = SOURCE.read_text(encoding="utf-8")
        start = source.index("void Logger::log(")
        end = source.index("std::string Logger::levelToString", start)
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            (root / "fixture.cpp").write_text(
                PRELUDE + source[start:end] + ACCEPTANCE, encoding="utf-8"
            )
            subprocess.run(
                [compiler, "-std=c++17", "-pthread", "fixture.cpp", "-o", "fixture"],
                cwd=root, check=True, timeout=30
            )
            subprocess.run([str(root / "fixture")], cwd=root, check=True, timeout=5)


if __name__ == "__main__":
    unittest.main()
