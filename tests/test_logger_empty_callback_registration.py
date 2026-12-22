#!/usr/bin/env python3
"""Check rejection of empty callback registrations using a synthetic file."""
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

int main(int argc, char** argv) {
    using namespace biofeedback;
    assert(argc == 2);
    ConfigManager configuration(argv[1]);
    Logger logger(configuration);
    assert(logger.isInitialized());

    std::vector<std::string> seen;
    logger.registerCallback([&](auto, const auto& text, const auto&) {
        seen.push_back(text);
    }, "fixture-existing");

    logger.registerCallback({}, "fixture-empty");
    logger.registerCallback({}, "fixture-existing");
    logger.info("fixture-message-one");
    logger.warning("fixture-message-two");
    logger.flush();

    assert((seen == std::vector<std::string>{"fixture-message-one", "fixture-message-two"}));
    assert(!logger.unregisterCallback("fixture-empty"));
    assert(logger.unregisterCallback("fixture-existing"));
    assert(logger.getStatistics().writeErrors.load() == 0);
}
"""


class LoggerEmptyCallbackTest(unittest.TestCase):
    @unittest.skipUnless(shutil.which("c++"), "Requires a C++17 compiler")
    def test_empty_registration_warns_once_and_leaves_existing_receiver_active(self):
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
            self.assertEqual(trial.stderr.count("Cannot register an empty callback"), 2)
            self.assertNotIn("threw exception", trial.stderr)
            content = (folder / "synthetic.log").read_text(encoding="utf-8")
            self.assertEqual(content.count("fixture-message-one"), 1)
            self.assertEqual(content.count("fixture-message-two"), 1)
