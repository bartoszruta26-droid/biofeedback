# SPDX-License-Identifier: MIT
"""Exercise the actual Logger flush/destructor with synthetic failing streams."""
import pathlib
import subprocess
import tempfile
import unittest

ROOT=pathlib.Path(__file__).resolve().parents[1]
HARNESS=r'''
#include <atomic>
#include <cassert>
#include <cstdlib>
#include <iostream>
#include <mutex>
#include <sstream>
#include <stdexcept>
#include <streambuf>
struct File {
    bool is_open()const{return true;}
    void flush(){throw std::runtime_error("synthetic flush failure");}
    bool operator!()const{return false;}
    void close(){}
};
struct Logger {
    std::mutex m_mutex;
    struct {std::atomic<int> writeErrors{0},flushOperations{0};} m_statistics;
    bool m_initialized=true;
    File m_logFile;
    void flush();
    ~Logger();
};
__FLUSH__
__DESTRUCTOR__
struct FailedBuffer: std::streambuf {
    int_type overflow(int_type) override {return traits_type::eof();}
};
int main(int argc,char** argv){
    const bool fail=argc>1&&std::string(argv[1])=="fail";
    if(!fail){
        std::ostringstream capture;
        auto* old=std::cerr.rdbuf(capture.rdbuf());
        {Logger logger;}
        std::cerr.rdbuf(old);
        assert(capture.str().find("Failed to flush log file")!=std::string::npos);
    }else{
        FailedBuffer failed;
        auto* old=std::cerr.rdbuf(&failed);
        std::cerr.exceptions(std::ios::badbit|std::ios::failbit);
        {Logger logger;}
        std::cerr.exceptions(std::ios::goodbit);
        std::cerr.clear();
        std::cerr.rdbuf(old);
    }
}
'''
class ShutdownWarning(unittest.TestCase):
    def test_warning_stream_cannot_escape_destructor(self):
        text=(ROOT/"src/core/Logger.cpp").read_text()
        def extract(first,last):
            a=text.index(first);b=text.index(last,a)
            return text[a:b]
        flush=extract("void Logger::flush()","LoggerStatistics Logger::getStatistics()")
        destructor=extract("Logger::~Logger()","Logger::Logger(Logger&&")
        with tempfile.TemporaryDirectory() as work:
            source=pathlib.Path(work)/"test.cpp"
            exe=pathlib.Path(work)/"test"
            source.write_text(HARNESS.replace("__FLUSH__",flush).replace("__DESTRUCTOR__",destructor))
            subprocess.run(["c++","-std=c++17","-Wall","-Wextra","-Werror",str(source),"-o",str(exe)],check=True)
            for mode in ("ok","fail"):
                with self.subTest(mode=mode):
                    subprocess.run(["bash","-c",'ulimit -c 0; exec "$@"', "bash",str(exe),mode],check=True)
if __name__=="__main__":unittest.main()

