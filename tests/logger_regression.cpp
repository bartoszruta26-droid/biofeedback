#include "core/Logger.hpp"
#include "core/ConfigManager.hpp"
#include <QTemporaryDir>
#include <QFile>
#include <QFileInfo>
#include <QDir>
#ifdef NDEBUG
#undef NDEBUG
#endif
#include <cassert>
#include <stdexcept>
#include <sstream>
#include <map>

static void testDiagnosticSummary() {
    biofeedback::LoggerStatistics counters;
    counters.verboseCount = 101;
    counters.debugCount = 202;
    counters.infoCount = 303;
    counters.warningCount = 404;
    counters.errorCount = 505;
    counters.criticalCount = 606;
    counters.totalMessages = 2121;
    counters.rotationCount = 707;
    counters.writeErrors = 808;
    counters.flushOperations = 909;

    std::istringstream input(counters.getSummary());
    std::map<std::string, std::string> rows;
    for (std::string row; std::getline(input, row);) {
        const auto separator = row.find(':');
        if (separator == std::string::npos) continue;
        const auto value = row.find_first_not_of(' ', separator + 1);
        assert(value != std::string::npos);
        assert(rows.emplace(row.substr(0, separator), row.substr(value)).second);
    }
    const std::map<std::string, std::string> expected{
        {"VERBOSE messages", "101"}, {"DEBUG messages", "202"},
        {"INFO messages", "303"}, {"WARNING messages", "404"},
        {"ERROR messages", "505"}, {"CRITICAL messages", "606"},
        {"TOTAL messages", "2121"}, {"Rotations", "707"},
        {"Write errors", "808"}, {"Flush operations", "909"},
    };
    assert(rows == expected);
}

int main() {
    testDiagnosticSummary();
    // BF-RPI-C06: reset per-message counters, not lifetime I/O counters.
    biofeedback::LoggerStatistics counters;
    counters.verboseCount = 1;
    counters.debugCount = 2;
    counters.infoCount = 3;
    counters.warningCount = 4;
    counters.errorCount = 5;
    counters.criticalCount = 6;
    counters.totalMessages = 21;
    counters.rotationCount = 7;
    counters.writeErrors = 8;
    counters.flushOperations = 9;
    for (int repeat = 0; repeat < 2; ++repeat) {
        counters.reset();
        assert(counters.verboseCount.load() == 0 && counters.debugCount.load() == 0);
        assert(counters.infoCount.load() == 0 && counters.warningCount.load() == 0);
        assert(counters.errorCount.load() == 0 && counters.criticalCount.load() == 0);
        assert(counters.totalMessages.load() == 0);
        assert(counters.rotationCount.load() == 7 && counters.writeErrors.load() == 8);
        assert(counters.flushOperations.load() == 9);
    }

    QTemporaryDir directory;
    assert(directory.isValid());
    biofeedback::ConfigManager config;
    config.setDefaults();
    config.setValue("logging.file",directory.filePath("diagnostic.log").toStdString());
    config.setValue("logging.console_output",false);
    biofeedback::Logger logger(config);
    assert(logger.isInitialized());
    {
        // Receiver failures are independent of file I/O and of later receivers.
        const auto before=logger.getStatistics().totalMessages.load();
        const auto writeErrors=logger.getStatistics().writeErrors.load();
        int received=0;
        logger.registerCallback([](auto,const auto&,const auto&) {
            throw std::runtime_error("synthetic standard receiver failure");
        },"a-standard-fixture");
        logger.registerCallback([](auto,const auto&,const auto&) {
            throw 41;
        },"b-unknown-fixture");
        logger.registerCallback([&](auto level,const auto& message,const auto& timestamp) {
            assert(!timestamp.empty());
            if(received==0) {
                assert(level==biofeedback::LogLevel::INFO);
                assert(message=="first synthetic receiver event");
            } else {
                assert(level==biofeedback::LogLevel::WARNING);
                assert(message=="second synthetic receiver event");
            }
            ++received;
        },"z-healthy-fixture");
        logger.info("first synthetic receiver event");
        assert(received==1);
        logger.warning("second synthetic receiver event");
        assert(received==2);
        assert(logger.getStatistics().totalMessages.load()==before+2);
        assert(logger.getStatistics().writeErrors.load()==writeErrors);
        assert(logger.unregisterCallback("a-standard-fixture"));
        assert(logger.unregisterCallback("b-unknown-fixture"));
        assert(logger.unregisterCallback("z-healthy-fixture"));
    }
    const auto initialMessages=logger.getStatistics().totalMessages.load();
    int calls=0;
    logger.registerCallback([&](auto,const auto&,const auto&) {
        ++calls;
        assert(logger.getLogLevel()==biofeedback::LogLevel::INFO);
        assert(logger.unregisterCallback("self"));
        logger.info("nested synthetic diagnostic");
    },"self");
    logger.registerCallback([](auto,const auto&,const auto&) {
        throw std::runtime_error("synthetic callback");
    },"throws");
    logger.info("synthetic diagnostic");
    assert(calls==1);
    logger.flush();
    assert(logger.isInitialized());
    biofeedback::Logger moved(std::move(logger));
    assert(!logger.isInitialized() && moved.isInitialized());
    moved.info("synthetic moved diagnostic");
    assert(moved.getStatistics().totalMessages.load()==initialMessages+3);
    moved.flush();
    const auto movedPath=moved.getLogPath();
    const auto movedCount=moved.getStatistics().totalMessages.load();
    config.setValue("logging.file",directory.filePath("assignment.log").toStdString());
    {
        biofeedback::Logger assigned(config);
        int inheritedCalls=0;
        moved.registerCallback([&](auto,const auto&,const auto&) { ++inheritedCalls; },"inherited");
        assigned=std::move(moved);
        assert(!moved.isInitialized());
        assert(assigned.isInitialized());
        assert(assigned.getLogPath()==movedPath);
        assert(assigned.getStatistics().totalMessages.load()==movedCount);
        assigned.info("synthetic assigned diagnostic");
        assert(inheritedCalls==1);
        assert(assigned.getStatistics().totalMessages.load()==movedCount+1);
        assigned.flush();
        assert(assigned.isInitialized());
        assert(assigned.unregisterCallback("inherited"));
    }
    const auto successfulPath=directory.filePath("successful.log");
    config.setValue("logging.file",successfulPath.toStdString());
    config.setValue("logging.max_size_mb",1);
    config.setValue("logging.rotate_count",2);
    {
        biofeedback::Logger successful(config);
        successful.info("synthetic archived sentinel");
        successful.info(std::string(1024*1024,'x'));
        assert(successful.isInitialized());
        assert(successful.getStatistics().rotationCount.load()==1);
        assert(successful.getStatistics().writeErrors.load()==0);
        successful.info("synthetic active sentinel");
        successful.flush();
        QFile archive(successfulPath+".1");
        assert(archive.open(QIODevice::ReadOnly));
        assert(archive.readAll().contains("synthetic archived sentinel"));
        QFile active(successfulPath);
        assert(active.open(QIODevice::ReadOnly));
        const auto activeData=active.readAll();
        assert(activeData.contains("Log file rotated"));
        assert(activeData.contains("synthetic active sentinel"));
        assert(!activeData.contains("synthetic archived sentinel"));
    }
#ifndef _WIN32
    // A directory at the archive destination makes rename fail. The active
    // diagnostic file must retain its sentinel instead of being truncated.
    const auto rotationPath=directory.filePath("rotation.log");
    assert(QDir().mkpath(rotationPath+".1"));
    config.setValue("logging.file",rotationPath.toStdString());
    config.setValue("logging.max_size_mb",1);
    // Keep the blocking .1 directory at the destination: with a larger
    // rotation count the archive loop moves it to .2 before rename.
    config.setValue("logging.rotate_count",1);
    biofeedback::Logger rotating(config);
    rotating.info("synthetic sentinel");
    rotating.info(std::string(1024*1024,'x'));
    rotating.flush();
    QFile stored(rotationPath);
    assert(stored.open(QIODevice::ReadOnly));
    assert(stored.readAll().contains("synthetic sentinel"));
    assert(rotating.getStatistics().writeErrors.load()>0);
    assert(rotating.getStatistics().rotationCount.load()==0);
    assert(QFileInfo(rotationPath+".1").isDir());

    // A blocked older archive must not cause the existing .1 file to be
    // replaced by the active log. Both generations must remain readable.
    const auto blockedPath=directory.filePath("blocked-shift.log");
    assert(QDir().mkpath(blockedPath+".2"));
    {
        QFile previous(blockedPath+".1");
        assert(previous.open(QIODevice::WriteOnly));
        assert(previous.write("synthetic previous generation")>0);
    }
    config.setValue("logging.file",blockedPath.toStdString());
    config.setValue("logging.rotate_count",2);
    biofeedback::Logger blocked(config);
    blocked.info("synthetic current generation");
    blocked.info(std::string(1024*1024,'x'));
    blocked.flush();
    QFile previous(blockedPath+".1");
    assert(previous.open(QIODevice::ReadOnly));
    assert(previous.readAll().contains("synthetic previous generation"));
    QFile current(blockedPath);
    assert(current.open(QIODevice::ReadOnly));
    assert(current.readAll().contains("synthetic current generation"));
    assert(blocked.getStatistics().writeErrors.load()>0);
    assert(blocked.getStatistics().rotationCount.load()==0);
#endif
    return 0;
}
