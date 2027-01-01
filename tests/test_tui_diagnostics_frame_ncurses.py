#!/usr/bin/env python3
"""Check diagnostic counter and label layout with real ncurses cells."""
from pathlib import Path
import errno
import os
import pty
import select
import shutil
import subprocess
import tempfile
import time
import unittest

ROOT = Path(__file__).resolve().parents[1]
FIXTURE = r"""
#include <algorithm>
#include <clocale>
#include <cstdint>
#include <cwchar>
#include <curses.h>
#include <mutex>
#include <string>
#include <vector>
#include "tui/SingleLineText.hpp"

struct QString {
    std::string toStdString() const {
        return "synthetic-quality-label-that-fills-the-narrow-column";
    }
};
struct LiveData {
    mutable std::mutex mutex;
    std::uint64_t validSampleCount = 18446744073709551615ULL;
    std::uint64_t invalidSampleCount = 18446744073709551614ULL;
    QString lastSampleQuality;
    double lastPeakForceN = 125.5;
    double lastMeanForceN = 93.25;
    std::uint32_t lastRepDurationMs = 4294967295U;
    std::uint32_t lastTimeToPeakMs = 4294967294U;
};
namespace sensor {
struct SerialCommunication {
    bool connected;
    bool isConnected() const { return connected; }
};
}
namespace tui {enum class Screen {Diagnostics};}

@FUNCTIONS@

chtype cell(int y, int x) { return mvinch(y,x)&A_CHARTEXT; }

bool shows(int row, int col, const std::string& value)
{
    for (const unsigned char ch: value) if (cell(row,col++)!=ch) return false;
    return true;
}

int check(int rows, int cols, bool connected)
{
    if (resizeterm(rows,cols)==ERR || erase()==ERR) return 23;
    drawDiagnostics(sensor::SerialCommunication{connected}, LiveData{});
    const int left=25, right=cols-3, bottom=rows-5;
    for (int row=8;row<20;++row) {
        if (cell(row,right)!=(ACS_VLINE&A_CHARTEXT) ||
            cell(row,right+1)!=' ') return 31;
    }
    for (int col=left+1;col<right;++col)
        if (cell(bottom,col)!=(ACS_HLINE&A_CHARTEXT)) return 32;
    if (!shows(11,left+2,"Probki poprawne: 18446744073709551615") ||
        !shows(12,left+2,"Probki odrzucone: 18446744073709551614")) return 33;
    if (!shows(15,left+2,"Szczyt 125.500000 N") ||
        !shows(16,left+2,"Srednia 93.250000 N") ||
        !shows(17,left+2,"Czas 4294967295 ms") ||
        !shows(18,left+2,"Do szczytu 4294967294 ms") ||
        !shows(19,left+2,"Historia: repozytorium serwera danych")) return 34;
    if (!shows(10,left+2,connected?"Adapter szeregowy: polaczony":"Adapter szeregowy: rozlaczony"))
        return 35;
    return 0;
}

int main()
{
    if (!std::setlocale(LC_CTYPE,"C.UTF-8") &&
        !std::setlocale(LC_CTYPE,"C.utf8")) return 21;
    if (!initscr()) return 22;
    int status=0;
    for (const int rows : {25, 32}) {
        for (const int cols : {72, 132}) {
            for (const bool connected : {false,true}) {
                status=check(rows,cols,connected);
                if (status) { endwin(); return status; }
            }
        }
    }
    endwin();
}
"""


class NcursesDiagnosticsPanel(unittest.TestCase):
    def test_diagnostics_numbers_do_not_overwrite_frame(self):
        compiler = shutil.which("c++")
        if not compiler:
            self.skipTest("C++17 compiler unavailable")
        main = (ROOT / "src/tui/main.cpp").read_text(encoding="utf-8")
        start = main.index("std::size_t prefixBytesForColumns(")
        end = main.index("// Caller holds live.mutex.", start)
        module = main.index("void drawModule(")
        geometry = main[module:main.index("    attron(", module)]
        geometry = geometry[geometry.index("    const int x"):].replace("info.title", '"DIAGNOSTYKA"')
        device = main.index("    case tui::Screen::Diagnostics:", module)
        device_end = main.index("    case tui::Screen::Settings:", device)
        fragment = """void drawDiagnostics(const sensor::SerialCommunication& serial,const LiveData& live) {
        """ + geometry + "switch(tui::Screen::Diagnostics){\n" + main[device:device_end] + "} }"
        with tempfile.TemporaryDirectory() as work:
            source = Path(work) / "fixture.cpp"
            output = source.with_suffix("")
            source.write_text(FIXTURE.replace("@FUNCTIONS@", main[start:end] + fragment), encoding="utf-8")
            subprocess.run([compiler, "-std=c++17", "-Wall", "-Wextra", "-Werror",
                            "-I", str(ROOT / "include"), str(source),
                            "-o", str(output), "-lncursesw"], check=True, timeout=30)
            master, slave = pty.openpty()
            try:
                run = subprocess.Popen([str(output)], stdin=slave, stdout=slave,
                                       stderr=subprocess.PIPE, env={**os.environ,"TERM":"xterm"},
                                       cwd=work)
                with run:
                    os.close(slave)
                    slave = -1
                    limit = time.monotonic() + 5
                    while run.poll() is None and time.monotonic() < limit:
                        if select.select([master], [], [], 0.1)[0]:
                            try:
                                os.read(master, 16384)
                            except OSError as err:
                                if err.errno != errno.EIO:
                                    raise
                                break
                    try:
                        _, errors = run.communicate(timeout=1)
                    except subprocess.TimeoutExpired:
                        run.kill()
                        run.communicate()
                        self.fail("terminal fixture timed out")
                    self.assertEqual(run.returncode, 0, errors.decode(errors="replace"))
            finally:
                os.close(master)
                if slave != -1:
                    os.close(slave)


if __name__ == "__main__":
    unittest.main()