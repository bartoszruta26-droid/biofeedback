#!/usr/bin/env python3
"""Distinguish a retained archive from a writable current log."""
from pathlib import Path
import shutil
import subprocess
import sys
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
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>

namespace fs = std::filesystem;
static unsigned archived = 0;
extern "C" int __real_rename(const char*, const char*);
extern "C" int __wrap_rename(const char* from, const char* to) {
    const int result = __real_rename(from, to);
    // A real rename in the temporary fixture succeeds before re-opening fails.
    if (result == 0 && std::string(to) == std::string(from) + ".1") {
        assert(fs::create_directory(from));
        ++archived;
    }
    return result;
}

int main(int argc, char** argv) {
    using namespace biofeedback;
    assert(argc == 2);
    const std::string path(argv[1]);
    ConfigManager configuration(path);
    Logger logger(configuration);
    assert(logger.isInitialized());

    bool delivered = false;
    logger.registerCallback([&](auto, const auto& text, const auto&) {
        if (text == "synthetic callback after failed rotation") delivered = true;
    },"fixture");
    logger.info("synthetic archive sentinel");
    logger.info(std::string(1024u*1024u,'x'));
    assert(archived == 1);
    assert(fs::is_directory(path));
    assert(!fs::exists(path+".2"));
    assert(!logger.isInitialized());
    assert(logger.getStatistics().rotationCount == 0);
    assert(logger.getStatistics().writeErrors > 0);
    std::ifstream input(path + ".1", std::ios::binary);
    assert(input.is_open());
    const std::string content{std::istreambuf_iterator<char>(input), std::istreambuf_iterator<char>()};
    assert(content.find("synthetic archive sentinel") != std::string::npos);

    logger.info("synthetic callback after failed rotation");
    assert(delivered);
}
"""


class LoggerRotationReopenDiagnosticTests(unittest.TestCase):
    @unittest.skipUnless(sys.platform.startswith("linux") and shutil.which("c++"),
                         "Requires Linux and a linker with --wrap")
    def test_archived_old_log_does_not_imply_file_logging_recovered(self):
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
                 str(folder / "main.cpp"), "-Wl,--wrap=rename", "-o", str(program)],
                check=False, cwd=folder, capture_output=True, text=True, timeout=30,
            )
            self.assertEqual(build.returncode, 0, build.stderr)
            trial = subprocess.run([str(program), str(folder / "synthetic.log")],
                                   check=False, cwd=folder, capture_output=True, text=True,
                                   timeout=10)
            self.assertEqual(trial.returncode, 0, trial.stderr)
            self.assertIn("The previous log was archived. File logging remains unavailable.", trial.stderr)
            self.assertNotIn("Continuing with original file", trial.stderr)


if __name__ == "__main__":
    unittest.main()
