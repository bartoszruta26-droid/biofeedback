#include "core/Logger.hpp"
#include "core/ConfigManager.hpp"
#include <QTemporaryDir>
#include <QFile>
#include <QFileInfo>
#include <QDir>
#include <cassert>
#include <stdexcept>
int main() {
    QTemporaryDir directory;
    assert(directory.isValid());
    biofeedback::ConfigManager config;
    config.setDefaults();
    config.setValue("logging.file",directory.filePath("diagnostic.log").toStdString());
    config.setValue("logging.console_output",false);
    biofeedback::Logger logger(config);
    assert(logger.isInitialized());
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
#endif
    return 0;
}
