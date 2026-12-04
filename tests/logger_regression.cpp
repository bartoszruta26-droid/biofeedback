#include "core/Logger.hpp"
#include "core/ConfigManager.hpp"
#include <QTemporaryDir>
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
    assert(moved.getStatistics().totalMessages.load()==3);
    moved.flush();
    return 0;
}
