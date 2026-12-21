#!/usr/bin/env python3
"""Exercise the actual Logger when the diagnostic file cannot be opened."""
from pathlib import Path
import shutil
import subprocess
from tempfile import TemporaryDirectory
import unittest

ROOT = Path(__file__).resolve().parents[1]
CONFIG = r"""
#pragma once
#include <string>
#include <utility>
namespace biofeedback {
class ConfigManager {
    std::string path_;
public:
    explicit ConfigManager(std::string path) : path_(std::move(path)) {}
    std::string getString(const std::string& key, const std::string& fallback) const {
        return key == "logging.file" ? path_ : fallback;
    }
    int getInt(const std::string&, int fallback) const { return fallback; }
    bool getBool(const std::string&, bool fallback) const { return fallback; }
};
}
"""

DRIVER = r"""
#include "core/Logger.hpp"
#include "core/ConfigManager.hpp"
#include <cassert>
#include <string>
#include <vector>

int main(int argc, char** argv) {
    assert(argc == 2);
    using namespace biofeedback;
    ConfigManager config(argv[1]);
    Logger logger(config);
    assert(!logger.isInitialized());
    assert(logger.isConsoleOutputEnabled());
    std::vector<std::string> messages;
    std::vector<LogLevel> levels;
    logger.registerCallback([&](LogLevel level, const std::string& message, const std::string& stamp) {
        assert(!stamp.empty());
        messages.push_back(message);
        levels.push_back(level);
    }, "fixture");
    logger.info("fixture-info-console");
    logger.warning("fixture-warning-console");
    logger.setConsoleOutput(false);
    logger.error("fixture-callback-only");
    logger.flush();
    assert(!logger.isInitialized());
    assert(!logger.isConsoleOutputEnabled());
    assert((messages == std::vector<std::string>{
        "fixture-info-console", "fixture-warning-console", "fixture-callback-only"}));
    assert((levels == std::vector<LogLevel>{LogLevel::INFO, LogLevel::WARNING, LogLevel::ERROR}));
    auto stats = logger.getStatistics();
    assert(stats.totalMessages == 3 && stats.infoCount == 1 &&
           stats.warningCount == 1 && stats.errorCount == 1);
}
"""


class LoggerDegradedConsoleTests(unittest.TestCase):
    @unittest.skipUnless(shutil.which("c++"), "Requires a C++17 compiler")
    def test_bad_file_preserves_console_routing_and_callback(self):
        with TemporaryDirectory() as work:
            folder = Path(work)
            include = folder / "include" / "core"
            include.mkdir(parents=True)
            (include / "ConfigManager.hpp").write_text(CONFIG, encoding="utf-8")
            (folder / "main.cpp").write_text(DRIVER, encoding="utf-8")
            blocked = folder / "synthetic.log"
            blocked.mkdir()  # A directory is not writable as a log file.
            build = subprocess.run(
                ["c++", "-std=c++17", "-pthread", "-I", str(include.parent),
                 "-I", str(ROOT / "include"), str(ROOT / "src/core/Logger.cpp"),
                 str(folder / "main.cpp"), "-o", str(folder / "test-logger")],
                cwd=folder, capture_output=True, text=True, timeout=30,
            )
            self.assertEqual(build.returncode, 0, build.stderr)
            trial = subprocess.run([str(folder / "test-logger"), str(blocked)],
                                   cwd=folder, capture_output=True, text=True, timeout=10)
            self.assertEqual(trial.returncode, 0, trial.stderr)
            self.assertIn("Diagnostic file logging is degraded", trial.stderr)
            self.assertIn("[INFO] fixture-info-console", trial.stdout)
            self.assertIn("[WARNING] fixture-warning-console", trial.stderr)
            self.assertNotIn("fixture-warning-console", trial.stdout)
            self.assertNotIn("fixture-info-console", trial.stderr)
            self.assertNotIn("fixture-callback-only", trial.stdout + trial.stderr)
            self.assertEqual(list(blocked.iterdir()), [])


if __name__ == "__main__":
    unittest.main()
