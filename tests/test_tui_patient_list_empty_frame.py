#!/usr/bin/env python3
"""Check the patient panel's empty state using only synthetic rows and ncurses cells."""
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
    bool isEmpty() const { return true; }
    bool operator==(const QString&) const { return true; }
};
struct QStringList {
    int indexOf(const QString&) const { return -1; }
    int size() const { return 0; }
    QString at(int) const { return {}; }
};
struct LiveData {
    mutable std::mutex mutex;
    QString selectedPatientId;
    bool trainingActive=false, sessionNeedsSave=false;
    struct Samples { bool isEmpty() const { return true; } } measurementSamples;
    int measurementDroppedCount=0;
};
namespace sensor {
struct SerialCommunication {
    bool isConnected() const { return false; }
};
}
namespace tui {
enum class Screen {Patients};
struct TuiModel {
 static std::size_t visibleWindowStart(std::size_t, std::size_t, std::size_t) { return 0; }
};
}
@FUNCTIONS@

chtype cell(int y,int x) { return mvinch(y,x)&A_CHARTEXT; }
bool shows(int row,int col,const std::string& value)
{
    for (const unsigned char ch: value) if (cell(row,col++)!=ch) return false;
    return true;
}
int check(int rows,int cols,bool ready,bool hasRows)
{
    if (resizeterm(rows,cols)==ERR || erase()==ERR) return 23;
    drawPatients(sensor::SerialCommunication{},LiveData{},
      hasRows?std::vector<std::string>{"Fikcyjna karta A","Fikcyjna karta B"}:std::vector<std::string>{},
      QStringList{},ready);
    const int left=25,right=cols-3,bottom=rows-5;
    for (int row=8;row<=12;++row)
        if (cell(row,right)!=(ACS_VLINE&A_CHARTEXT) || cell(row,right+1)!=' ') return 31;
    if (cell(bottom,left+2)!=(ACS_HLINE&A_CHARTEXT)) return 32;
    if (!shows(8,left+2,ready?"Karty ze wspolnego repozytorium.":"Lista nieaktualna lub niedostepna.") ||
        !shows(9,left+2,ready?"R - odswiez.":"R - ponow odczyt.")) return 33;
    if (hasRows && (!shows(10,left+12,"Fikcyjna karta A") || !shows(11,left+12,"Fikcyjna karta B")))
        return 34;
    if (!hasRows && (!shows(10,left+2,"Brak widocznych kart pacjentow.") ||
        !shows(11,left+2,"Lista jest pusta lub brak dostepu."))) return 35;
    return 0;
}
int main()
{
    if (!std::setlocale(LC_CTYPE,"C.UTF-8") &&
        !std::setlocale(LC_CTYPE,"C.utf8")) return 21;
    if (!initscr()) return 22;
    for (int rows : {25, 32}) for (int cols : {72, 132}) for (bool ready : {false,true})
        for (bool hasRows : {false,true}) if (const int code=check(rows,cols,ready,hasRows)) {
            endwin(); return code;
        }
    endwin();
}
"""


class NcursesPatientsPanel(unittest.TestCase):
    def test_list_help_and_empty_reason_remain_inside_frame(self):
        compiler = shutil.which("c++")
        if not compiler:
            self.skipTest("C++17 compiler unavailable")
        main = (ROOT / "src/tui/main.cpp").read_text(encoding="utf-8")
        start = main.index("std::size_t prefixBytesForColumns(")
        end = main.index("// Caller holds live.mutex.", start)
        module = main.index("void drawModule(")
        geometry = main[module:main.index("    attron(", module)]
        geometry = geometry[geometry.index("    const int x"):].replace("info.title", '"PACJENCI"')
        case = main.index("    case tui::Screen::Patients:", module)
        case_end = main.index("    case tui::Screen::Training:", case)
        fragment = """void drawPatients(const sensor::SerialCommunication& serial,const LiveData& live,
                                          const std::vector<std::string>& patientSummaries,
                                          const QStringList& patientIds, bool patientListReady) {
        """ + geometry + "switch(tui::Screen::Patients){\n" + main[case:case_end] + "} }"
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