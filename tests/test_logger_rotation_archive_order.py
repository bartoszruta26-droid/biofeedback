#!/usr/bin/env python3
"""Check chronological retention of multiple synthetic diagnostic archives."""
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
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>

namespace fs = std::filesystem;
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
    Logger logger(configuration);
    assert(logger.isInitialized());

    const auto marker=[](int generation) {
        return "synthetic archive generation " + std::to_string(generation) + ";\n";
    };
    for(int generation=1;generation<=4;++generation) {
        auto label=marker(generation);
        label.pop_back();
        logger.info(label);
        logger.info(std::string(1024u*1024u,'x'));
        logger.flush();

        assert(logger.isInitialized());
        assert(logger.getStatistics().rotationCount == static_cast<unsigned>(generation));
        assert(logger.getStatistics().writeErrors == 0);
        const auto active=read(path);
        assert(active.find("Log file rotated")!=std::string::npos);
        assert(active.find("synthetic archive generation")==std::string::npos);
        for(int step=1;step<=3;++step) {
            const auto archive=path+"."+std::to_string(step);
            if(step>generation) {
                assert(!fs::exists(archive));
                continue;
            }
            const auto contents=read(archive);
            for(int known=1;known<=generation;++known) {
                const bool present=contents.find(marker(known))!=std::string::npos;
                assert(present == (known == generation-step+1));
            }
        }
        assert(!fs::exists(path+".4"));
    }
}
"""


class LoggerArchiveOrderTests(unittest.TestCase):
    @unittest.skipUnless(shutil.which("c++"), "Requires a C++17 compiler")
    def test_four_rotations_keep_the_three_most_recent_archives_in_order(self):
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
            self.assertEqual(trial.stderr, "")


if __name__ == "__main__":
    unittest.main()
