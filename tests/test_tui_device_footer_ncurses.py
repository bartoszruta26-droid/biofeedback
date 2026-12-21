#!/usr/bin/env python3
"""Check device status and the bottom frame in a real ncurses window."""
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
#include <cwchar>
#include <curses.h>
#include <mutex>
#include <string>
#include <vector>
#include "tui/SingleLineText.hpp"

struct LiveData {
    mutable std::mutex mutex;
    std::string measurementMessage = "Message from a synthetic source, longer than the narrow panel.";
};
namespace sensor {
struct SerialCommunication {
    bool connected;
    bool isConnected() const { return connected; }
    std::string getPortName() const {
        return "/dev/synthetic-port-with-a-long-label-to-exercise-clipping";
    }
};
}
namespace tui {
enum class Screen {Devices};
struct TuiModel {
    static std::size_t visibleWindowStart(std::size_t, std::size_t, std::size_t) { return 0; }
};
}

@FUNCTIONS@

chtype cell(int y, int x) { return mvinch(y,x)&A_CHARTEXT; }

int check(int rows, int cols, bool connected)
{
    if (resizeterm(rows,cols)==ERR || erase()==ERR) return 23;
    drawDevices(sensor::SerialCommunication{connected}, LiveData{});
    const int left=25, right=cols-3, bottom=rows-5;
    if (cell(bottom,left)!=(ACS_LLCORNER&A_CHARTEXT) ||
        cell(bottom,right)!=(ACS_LRCORNER&A_CHARTEXT)) return 31;
    for (int col=left+1;col<right;++col)
        if (cell(bottom,col)!=(ACS_HLINE&A_CHARTEXT)) return 32;
    for (int row=rows-7;row<=rows-6;++row) {
        if (cell(row,right)!=(ACS_VLINE&A_CHARTEXT) ||
            cell(row,right+1)!=' ') return 33;
    }
    if (cell(rows-7,left+2)!=(connected?'P':'S') ||
        cell(rows-6,left+2)!='M') return 34;
    if (cols==132 && cell(rows-6,left+2+61)!='.') return 35;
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


class NcursesDeviceFooter(unittest.TestCase):
    def test_device_footer_preserves_frame_on_resize(self):
        compiler = shutil.which("c++")
        if not compiler:
            self.skipTest("C++17 compiler unavailable")
        main = (ROOT / "src/tui/main.cpp").read_text(encoding="utf-8")
        start = main.index("std::size_t prefixBytesForColumns(")
        end = main.index("// Caller holds live.mutex.", start)
        module = main.index("void drawModule(")
        geometry = main[module:main.index("    attron(", module)]
        geometry = geometry[geometry.index("    const int x"):].replace("info.title", '"URZADZENIA"')
        device = main.index("    case tui::Screen::Devices:", module)
        device_end = main.index("    case tui::Screen::Diagnostics:", device)
        fragment = """void drawDevices(const sensor::SerialCommunication& serial,const LiveData& live) {
            const std::vector<std::string> ports;
            const std::size_t selectedPort=0;
        """ + geometry + "switch(tui::Screen::Devices){\n" + main[device:device_end] + "} }"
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