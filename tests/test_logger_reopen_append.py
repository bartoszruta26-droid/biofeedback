#!/usr/bin/env python3
"""Check persistence across Logger lifetimes using a synthetic file."""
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
    int getInt(const std::string&, int fallback) const { return fallback; }
    bool getBool(const std::string&, bool) const { return false; }
};
}
"""

DRIVER = r"""
#include "core/Logger.hpp"
#include "core/ConfigManager.hpp"
#include <cassert>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

static std::string read(const std::string& path) {
    std::ifstream input(path, std::ios::binary);
    assert(input.is_open());
    return {std::istreambuf_iterator<char>(input), std::istreambuf_iterator<char>()};
}

int main(int argc, char** argv) {
    using namespace biofeedback;
    assert(argc == 2);
    const std::string path(argv[1]);
    ConfigManager configuration(path);
    const std::string seed = "fixture-existing-history\n";
    assert(read(path) == seed);
    std::string firstSnapshot;
    {
        Logger logger(configuration);
        assert(logger.isInitialized());
        logger.info("fixture-first-lifetime");
        const auto flushes = logger.getStatistics().flushOperations.load();
        logger.flush();
        assert(logger.getStatistics().flushOperations == flushes + 1);
        firstSnapshot = read(path);
        assert(firstSnapshot.rfind(seed, 0) == 0);
        assert(firstSnapshot.find("fixture-first-lifetime\n") != std::string::npos);
    }
    const auto previous = read(path);
    assert(previous == firstSnapshot);
    {
        Logger logger(configuration);
        assert(logger.isInitialized());
        auto initial = logger.getStatistics();
        assert(initial.totalMessages == 1 && initial.infoCount == 1 && initial.warningCount == 0);
        std::vector<std::string> delivered;
        logger.registerCallback([&](LogLevel, const std::string& text, const std::string&) {
            delivered.push_back(text);
        }, "current-lifetime");
        assert(delivered.empty());
        logger.warning("fixture-second-lifetime");
        logger.flush();
        const auto current = read(path);
        assert(current.rfind(previous, 0) == 0);
        assert(current.substr(previous.size()).find("fixture-second-lifetime\n") != std::string::npos);
        assert((delivered == std::vector<std::string>{"fixture-second-lifetime"}));
        auto final = logger.getStatistics();
        assert(final.totalMessages == initial.totalMessages + 1 && final.warningCount == 1 &&
               final.infoCount == initial.infoCount);
        assert(final.writeErrors == 0 && final.rotationCount == 0);
    }
}
"""


class LoggerReopenAppendTests(unittest.TestCase):
    @unittest.skipUnless(shutil.which("c++"), "Requires a C++17 compiler")
    def test_reopening_preserves_flushed_history_without_replaying_it(self):
        with TemporaryDirectory() as work:
            folder = Path(work)
            include = folder / "include" / "core"
            include.mkdir(parents=True)
            (include / "ConfigManager.hpp").write_text(CONFIG, encoding="utf-8")
            (folder / "main.cpp").write_text(DRIVER, encoding="utf-8")
            log = folder / "synthetic.log"
            log.write_bytes(b"fixture-existing-history\n")
            program = folder / "logger-test"
            build = subprocess.run(
                ["c++", "-std=c++17", "-pthread", "-I", str(include.parent),
                 "-I", str(ROOT / "include"), str(ROOT / "src/core/Logger.cpp"),
                 str(folder / "main.cpp"), "-o", str(program)],
                check=False, cwd=folder, capture_output=True, text=True, timeout=30,
            )
            self.assertEqual(build.returncode, 0, build.stderr)
            trial = subprocess.run([str(program), str(log)], check=False, cwd=folder,
                                   capture_output=True, text=True, timeout=10)
            self.assertEqual(trial.returncode, 0, trial.stderr)
            self.assertEqual(trial.stderr, "")
            final = log.read_bytes()
            self.assertEqual(final.count(b"fixture-first-lifetime\n"), 1)
            self.assertEqual(final.count(b"fixture-second-lifetime\n"), 1)
