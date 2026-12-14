#include <gtest/gtest.h>
#include <sstream>
#include "metrics/logger.hpp"
#include <thread>
#include <vector>

using namespace metrics;

TEST(Logger, FiltersMessagesBelowMinLevel) {
    std::ostringstream out;
    Logger log(out, LogLevel::Warn);

    log.log(LogLevel::Info, "hidden");
    log.log(LogLevel::Error, "shown");

    EXPECT_EQ(out.str(), "[ERROR] shown\n");
}

TEST(Logger, SetLevelChangesFilteringAtRuntime) {
    std::ostringstream out;

    Logger log(out, LogLevel::Debug);
    log.log(LogLevel::Info, "before");

    log.set_level(LogLevel::Error);
    log.log(LogLevel::Info, "after");

    EXPECT_EQ(out.str(), "[INFO] before\n");
}

TEST(Logger, TestPrefixes) {
    std::ostringstream out;

    Logger log(out, LogLevel::Debug);
    log.log(LogLevel::Info, "Information!");
    log.log(LogLevel::Debug, "Debugging!");
    log.log(LogLevel::Warn, "Warning!");
    log.log(LogLevel::Error, "Erroring!");

    EXPECT_EQ(out.str(), "[INFO] Information!\n[DEBUG] Debugging!\n[WARN] Warning!\n[ERROR] Erroring!\n");
}

TEST(Logger, ConcurrentLoggingFromManyThreads) {
    std::ostringstream out;
    Logger log(out, LogLevel::Debug);

    constexpr int kThreads = 4;
    constexpr int kMessagesPerThread = 1000;

    std::vector<std::thread> threads;
    for (int t = 0; t < kThreads; ++t) {
        threads.emplace_back([&log] {
            for (int i = 0; i < kMessagesPerThread; ++i) {
                log.log(LogLevel::Info, "x");
            }
        });
    }
    for (auto& th : threads) {
        th.join();
    }

    // Every line is "[INFO] x\n" = 9 characters; nothing lost, nothing torn.
    const std::string expected_line = "[INFO] x\n";
    EXPECT_EQ(out.str().size(), kThreads * kMessagesPerThread * expected_line.size());
}