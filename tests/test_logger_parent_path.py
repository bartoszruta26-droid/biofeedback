#!/usr/bin/env python3
"""Exercise real Logger's startup diagnostics using only temporary paths."""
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

int main(int argc, char **argv) {
    assert(argc == 3);
    using namespace biofeedback;
    ConfigManager config(argv[1]);
    Logger logger(config);
    assert(logger.isInitialized() == (std::string(argv[2]) == "usable"));
    unsigned notifications = 0;
    logger.registerCallback([&](LogLevel, const std::string& message, const std::string&) {
        assert(message == "synthetic-entry");
        ++notifications;
    }, "fixture");
    logger.warning("synthetic-entry");
    logger.flush();
    assert(notifications == 1);
}
"""


@unittest.skipUnless(shutil.which("c++"), "Requires a C++17 compiler")
class LoggerParentPathTests(unittest.TestCase):
    def test_existing_directory_and_existing_regular_file_are_distinct(self):
        with TemporaryDirectory() as work:
            folder = Path(work)
            include = folder / "include" / "core"
            include.mkdir(parents=True)
            (include / "ConfigManager.hpp").write_text(CONFIG, encoding="utf-8")
            (folder / "main.cpp").write_text(DRIVER, encoding="utf-8")
            executable = folder / "logger"
            build = subprocess.run(
                ["c++", "-std=c++17", "-pthread", "-I", str(include.parent), "-I",
                 str(ROOT / "include"), str(ROOT / "src/core/Logger.cpp"),
                 str(folder / "main.cpp"), "-o", str(executable)],
                cwd=folder, capture_output=True, text=True, timeout=30,
            )
            self.assertEqual(0, build.returncode, build.stderr)
            for configuration in ("directory", "file"):
                with self.subTest(configuration=configuration):
                    parent = folder / configuration
                    log = parent / "synthetic.log"
                    usable = configuration == "directory"
                    if usable:
                        parent.mkdir()
                    else:
                        parent.write_bytes(b"untouched fixture")
                    trial = subprocess.run(
                        [str(executable), str(log), "usable" if usable else "blocked"],
                        cwd=folder, capture_output=True, text=True, timeout=10,
                    )
                    self.assertEqual(0, trial.returncode, trial.stderr)
                    self.assertIn("[WARNING] synthetic-entry", trial.stderr)
                    if usable:
                        self.assertNotIn("Log parent path is not a directory", trial.stderr)
                        self.assertIn("synthetic-entry", log.read_text(encoding="utf-8"))
                    else:
                        self.assertNotIn("Log directory already exists:", trial.stdout)
                        self.assertIn("Log parent path is not a directory:", trial.stderr)
                        self.assertIn("Diagnostic file logging is degraded", trial.stderr)
                        self.assertEqual(b"untouched fixture", parent.read_bytes())


if __name__ == "__main__":
    unittest.main()
