#!/usr/bin/env python3
"""Check console switches without disabling file or callback output."""
from pathlib import Path
import shutil
import subprocess
from tempfile import TemporaryDirectory
import unittest

ROOT = Path(__file__).resolve().parents[1]
CONFIG = r"""
#pragma once
#include <string>
namespace biofeedback {
class ConfigManager {
    std::string path_;
public:
    explicit ConfigManager(const std::string& path) : path_(path) {}
    std::string getString(const std::string& key, const std::string& fallback) const {
        return key == "logging.file" ? path_ : fallback;
    }
    int getInt(const std::string& key, int fallback) const {
        if (key == "logging.max_size_mb") return 1;
        if (key == "logging.rotate_count") return 3;
        return fallback;
    }
    bool getBool(const std::string&, bool) const { return false; }
};
}
"""

DRIVER = r"""
#include "core/Logger.hpp"
#include "core/ConfigManager.hpp"
#include <cassert>
#include <string>
#include <vector>

int main(int argc,char** argv){
    using namespace biofeedback;
    assert(argc==2);
    ConfigManager configuration(argv[1]);
    Logger logger(configuration);
    assert(logger.isInitialized());
    const auto baseline=logger.getStatistics().totalMessages.load();
    std::vector<std::string> seen;
    logger.registerCallback([&](auto,const auto& message,const auto& stamp){
        assert(!stamp.empty());seen.push_back(message);
    },"fictional");
    logger.info("fixture-initial-info");
    logger.warning("fixture-initial-warning");
    logger.setConsoleOutput(true);
    logger.info("fixture-enabled-info");
    logger.warning("fixture-enabled-warning");
    logger.setConsoleOutput(false);
    logger.info("fixture-final-info");
    logger.warning("fixture-final-warning");
    logger.flush();
    assert((seen==std::vector<std::string>{"fixture-initial-info","fixture-initial-warning",
       "fixture-enabled-info","fixture-enabled-warning","fixture-final-info","fixture-final-warning"}));
    assert(logger.getStatistics().totalMessages.load()==baseline+6);
    assert(logger.getStatistics().writeErrors.load()==0);
}
"""


class LoggerConsoleSwitchTest(unittest.TestCase):
    @unittest.skipUnless(shutil.which("c++"), "Requires a C++17 compiler")
    def test_console_switch_only_changes_the_console_sink(self):
        with TemporaryDirectory() as work:
            folder = Path(work)
            include = folder / "include" / "core"
            include.mkdir(parents=True)
            (include / "ConfigManager.hpp").write_text(CONFIG, encoding="utf-8")
            (folder / "main.cpp").write_text(DRIVER, encoding="utf-8")
            program = folder / "logger-test"
            build = subprocess.run(
                ["c++", "-std=c++17", "-pthread", "-I", str(include.parent),
                 "-I", str(ROOT / "include"), str(ROOT / "src/core/Logger.cpp"),
                 str(folder / "main.cpp"), "-o", str(program)],
                check=False, cwd=folder, capture_output=True, text=True, timeout=30,
            )
            self.assertEqual(build.returncode, 0, build.stderr)
            trial = subprocess.run([str(program), str(folder / "synthetic.log")],
                                   check=False, cwd=folder, capture_output=True, text=True,
                                   timeout=10)
            self.assertEqual(trial.returncode, 0, trial.stderr)
            self.assertIn("fixture-enabled-info", trial.stdout)
            self.assertNotIn("fixture-enabled-warning", trial.stdout)
            self.assertIn("fixture-enabled-warning", trial.stderr)
            self.assertNotIn("fixture-enabled-info", trial.stderr)
            both = trial.stdout + trial.stderr
            content = (folder / "synthetic.log").read_text(encoding="utf-8")
            for phase in ("initial", "enabled", "final"):
                for level in ("info", "warning"):
                    marker = f"fixture-{phase}-{level}"
                    self.assertEqual(content.count(marker), 1)
                    self.assertEqual(both.count(marker), int(phase == "enabled"))


if __name__ == "__main__":
    unittest.main()
