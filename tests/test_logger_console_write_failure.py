#!/usr/bin/env python3
"""Exercise real Logger with a failed C++ console stream and a synthetic log."""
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
#include <iostream>
#include <stdexcept>
#include <streambuf>
#include <string>
#include <vector>

struct FailingConsole : std::streambuf {
    std::streamsize xsputn(const char*, std::streamsize) override { return 0; }
    int overflow(int) override { return traits_type::eof(); }
};

int main(int argc, char** argv) {
    assert(argc == 3);
    using namespace biofeedback;
    ConfigManager config(argv[1]);
    Logger logger(config);
    assert(logger.isInitialized());

    const std::string mode(argv[2]);
    std::ostream& broken = mode == "stderr" ? std::cerr : std::cout;
    FailingConsole failure;
    auto* previous = broken.rdbuf(&failure);
    const auto flags = broken.exceptions();
    // Model both ordinary stream-state reporting and an exception-enabled caller.
    if (mode != "failbit") broken.exceptions(std::ios_base::badbit);

    std::vector<std::string> messages;
    logger.registerCallback([&](LogLevel, const std::string& message, const std::string&) {
        messages.push_back(message);
    }, "fixture");
    const auto errors = logger.getStatistics().writeErrors.load();
    bool threw = false;
    try {
        if (mode == "stderr") logger.warning("synthetic console failure");
        else logger.info("synthetic console failure");
    } catch (...) { threw = true; }

    broken.exceptions(std::ios_base::goodbit);
    broken.rdbuf(previous);
    broken.exceptions(flags);
    logger.info("synthetic later event");
    logger.flush();

    assert(!threw);
    assert(logger.isInitialized());
    assert(logger.getStatistics().writeErrors.load() == errors + 1);
    assert((messages == std::vector<std::string>{"synthetic console failure", "synthetic later event"}));
}
"""


@unittest.skipUnless(shutil.which("c++"), "Requires a C++17 compiler")
class LoggerConsoleWriteFailureTests(unittest.TestCase):
    def test_console_failure_leaves_file_and_callbacks_working(self):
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
            for mode in ("failbit", "stdout", "stderr"):
                with self.subTest(mode=mode):
                    log = folder / (mode + ".log")
                    run = subprocess.run(
                        [str(executable), str(log), mode],
                        cwd=folder, capture_output=True, text=True, timeout=10,
                    )
                    self.assertEqual(0, run.returncode, run.stderr)
                    text = log.read_text(encoding="utf-8")
                    self.assertEqual(text.count("synthetic console failure"), 1)
                    self.assertEqual(text.count("synthetic later event"), 1)
                    self.assertIn("synthetic later event", run.stdout)
                    # An exception-enabled stdout can also affect its tied stderr.
                    if mode == "failbit":
                        self.assertIn("Console log write failed", run.stderr)


if __name__ == "__main__":
    unittest.main()
