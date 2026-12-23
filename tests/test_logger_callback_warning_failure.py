#!/usr/bin/env python3
"""A diagnostic warning must not stop dispatch to later subscribers."""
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

struct BrokenWarningStream : std::streambuf {
    std::streamsize xsputn(const char*, std::streamsize) override { return 0; }
    int overflow(int) override { return traits_type::eof(); }
};

int main(int argc, char** argv) {
    assert(argc == 3);
    using namespace biofeedback;
    ConfigManager config(argv[1]);
    Logger logger(config);
    logger.setConsoleOutput(false);
    assert(logger.isInitialized());
    std::vector<std::string> received;
    logger.registerCallback([](LogLevel, const std::string&, const std::string&) {
        throw std::runtime_error("synthetic first callback");
    }, "a");
    logger.registerCallback([](LogLevel, const std::string&, const std::string&) {
        throw 5;
    }, "b");
    logger.registerCallback([&](LogLevel, const std::string& message, const std::string&) {
        received.push_back(message);
    }, "c");
    const auto errors = logger.getStatistics().writeErrors.load();
    const bool broken = std::string(argv[2]) == "broken";
    BrokenWarningStream bad;
    const auto flags = std::cerr.exceptions();
    std::streambuf* previous = nullptr;
    if (broken) {
        previous = std::cerr.rdbuf(&bad);
        std::cerr.exceptions(std::ios_base::badbit);
    }
    bool threw = false;
    try { logger.info("synthetic message"); }
    catch (...) { threw = true; }
    if (broken) {
        std::cerr.exceptions(std::ios_base::goodbit);
        std::cerr.rdbuf(previous);
        std::cerr.exceptions(flags);
    }
    logger.flush();
    assert(!threw);
    assert((received == std::vector<std::string>{"synthetic message"}));
    assert(logger.isInitialized() && logger.getStatistics().writeErrors.load() == errors);
}
"""


@unittest.skipUnless(shutil.which("c++"), "Requires a C++17 compiler")
class LoggerCallbackWarningTests(unittest.TestCase):
    def test_throwing_callbacks_do_not_block_the_next_receiver(self):
        with TemporaryDirectory() as work:
            folder = Path(work)
            include = folder / "include" / "core"
            include.mkdir(parents=True)
            (include / "ConfigManager.hpp").write_text(CONFIG, encoding="utf-8")
            (folder / "driver.cpp").write_text(DRIVER, encoding="utf-8")
            executable = folder / "logger"
            build = subprocess.run(
                ["c++", "-std=c++17", "-pthread", "-I", str(include.parent), "-I",
                 str(ROOT / "include"), str(ROOT / "src/core/Logger.cpp"),
                 str(folder / "driver.cpp"), "-o", str(executable)],
                cwd=folder, capture_output=True, text=True, timeout=30,
            )
            self.assertEqual(build.returncode, 0, build.stderr)
            for mode in ("healthy", "broken"):
                with self.subTest(mode=mode):
                    log = folder / (mode + ".log")
                    run = subprocess.run([str(executable), str(log), mode], cwd=folder,
                                         capture_output=True, text=True, timeout=10)
                    self.assertEqual(run.returncode, 0, run.stderr)
                    self.assertEqual(log.read_text(encoding="utf-8").count("synthetic message"), 1)
                    if mode == "healthy":
                        self.assertIn("Callback 'a' threw exception: synthetic first callback", run.stderr)
                        self.assertIn("Callback 'b' threw unknown exception", run.stderr)
