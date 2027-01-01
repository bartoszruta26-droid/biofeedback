#!/usr/bin/env python3
"""Check the exact byte threshold of the diagnostic log on synthetic text."""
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
        return key == "logging.max_size_mb" ? 1 : fallback;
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
    const std::string archive=path+".1";
    ConfigManager configuration(path);
    Logger logger(configuration);
    assert(logger.isInitialized());
    logger.flush();
    const auto initial=fs::file_size(path);
    logger.info("fixture");
    logger.flush();
    const auto after=fs::file_size(path);
    const auto overhead=after-initial-std::string("fixture").size();
    constexpr std::size_t limit=1024u*1024u;
    const std::string suffix=u8"fixture-granica-ł";
    assert(after+overhead+suffix.size()<limit);
    const std::string padding(limit-after-overhead-suffix.size(),'x');
    logger.info(padding+suffix);
    logger.flush();
    assert(fs::file_size(path)==limit);
    assert(!fs::exists(archive));
    assert(logger.getStatistics().rotationCount == 0);
    const auto exact=read(path);
    assert(exact.find(suffix+"\n")!=std::string::npos);

    const std::string extra="fixture-over-limit";
    logger.info(extra);
    logger.flush();
    assert(logger.isInitialized());
    assert(logger.getStatistics().rotationCount == 1);
    assert(logger.getStatistics().writeErrors == 0);
    const auto archived=read(archive);
    assert(archived.rfind(exact,0)==0);
    assert(archived.size()==limit+overhead+extra.size());
    assert(archived.find(extra+"\n",limit)!=std::string::npos);
    assert(read(path).find(extra)==std::string::npos);
}
"""


class LoggerExactRotationLimitTests(unittest.TestCase):
    @unittest.skipUnless(shutil.which("c++"), "Requires a C++17 compiler")
    def test_equal_limit_stays_active_and_next_record_is_archived(self):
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
