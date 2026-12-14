#include "core/DebugManager.hpp"
#include <QCoreApplication>

#include <atomic>
#include <chrono>
#include <cstdlib>
#include <future>
#include <thread>

using core::DebugLevel;
using core::DebugManager;

int main(int argc, char** argv) {
    QCoreApplication app(argc, argv);
    auto& manager = DebugManager::instance();
    manager.setConsoleOutputEnabled(false);
    manager.setMinimumLogLevel(DebugLevel::WARNING);
    manager.resetStatistics();

    std::atomic<int> delivered{0};
    manager.registerDebugCallback([&](const QString&, const QString&) {
        // The callback can inspect or update the filter without deadlocking
        // the dispatch owner. Do not retain real diagnostic messages.
        const auto level = manager.minimumLogLevel();
        manager.setMinimumLogLevel(level);
        delivered.fetch_add(1, std::memory_order_relaxed);
    });
    auto initial = std::async(std::launch::async, [&] {
        manager.sendDebugMessage(QStringLiteral("synthetic filtered"), DebugLevel::INFO);
        manager.sendDebugMessage(QStringLiteral("synthetic accepted"), DebugLevel::WARNING);
    });
    if (initial.wait_for(std::chrono::seconds(3)) != std::future_status::ready)
        std::abort();
    initial.get();
    if (delivered.load() != 1 || manager.getTotalMessageCount() != 1)
        std::abort();

    auto concurrent = std::async(std::launch::async, [&] {
        std::thread writer([&] {
            for (int i = 0; i < 1000; ++i)
                manager.setMinimumLogLevel(i % 2 ? DebugLevel::WARNING : DebugLevel::INFO);
        });
        std::thread producer([&] {
            for (int i = 0; i < 1000; ++i)
                manager.sendDebugMessage(QStringLiteral("synthetic concurrent"), DebugLevel::WARNING);
        });
        writer.join();
        producer.join();
    });
    if (concurrent.wait_for(std::chrono::seconds(5)) != std::future_status::ready)
        std::abort();
    concurrent.get();
    if (delivered.load() != 1001 || manager.getTotalMessageCount() != 1001)
        std::abort();
    manager.setMinimumLogLevel(DebugLevel::ERROR);
    manager.sendDebugMessage(QStringLiteral("synthetic filtered"), DebugLevel::WARNING);
    manager.sendDebugMessage(QStringLiteral("synthetic accepted"), DebugLevel::ERROR);
    if (delivered.load() != 1002 || manager.getTotalMessageCount() != 1002)
        std::abort();
    std::atomic<int> resets{0};
    const auto connection = QObject::connect(&manager, &DebugManager::statisticsReset, &app, [&] {
        if (manager.getMessageCount(QStringLiteral("ERROR")) != 0 ||
            manager.getTotalMessageCount() != 0)
            std::abort();
        resets.fetch_add(1, std::memory_order_relaxed);
    }, Qt::DirectConnection);
    auto reset = std::async(std::launch::async, [&] { manager.resetStatistics(); });
    if (reset.wait_for(std::chrono::seconds(3)) != std::future_status::ready)
        std::abort();
    reset.get();
    if (resets.load() != 1)
        std::abort();
    QObject::disconnect(connection);
    manager.unregisterDebugCallback();
    return 0;
}
