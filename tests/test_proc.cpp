#include <gtest/gtest.h>

#include <cstdio>
#include <fstream>
#include <sstream>

#include "metrics/proc.hpp"

using namespace metrics;

TEST(ParseCpuLine, ParsesModernKernelLine) {
    auto t = parse_cpu_line("cpu  1483 0 243 12557 63 0 12 21 0 0");
    ASSERT_TRUE(t.has_value());
    EXPECT_EQ(t->user, 1483u);
    EXPECT_EQ(t->system, 243u);
    EXPECT_EQ(t->idle, 12557u);
    EXPECT_EQ(t->iowait, 63u);
    EXPECT_EQ(t->steal, 21u);
    EXPECT_EQ(t->total(), 1483u + 243u + 12557u + 63u + 12u + 21u);
    EXPECT_EQ(t->idle_total(), 12557u + 63u);
}

TEST(ParseCpuLine, AcceptsOldKernelWithFourFields) {
    auto t = parse_cpu_line("cpu 10 20 30 40");
    ASSERT_TRUE(t.has_value());
    EXPECT_EQ(t->idle, 40u);
    EXPECT_EQ(t->iowait, 0u);   // not present -> stays 0 thanks to "= 0"
}

TEST(ParseCpuLine, RejectsPerCoreLine) {
    EXPECT_FALSE(parse_cpu_line("cpu0 402 0 109 6615 39 0 3 10 0 0").has_value());
}

TEST(ParseCpuLine, RejectsGarbage) {
    EXPECT_FALSE(parse_cpu_line("").has_value());
    EXPECT_FALSE(parse_cpu_line("intr 12345").has_value());
    EXPECT_FALSE(parse_cpu_line("cpu  1 2 abc 4").has_value());
    EXPECT_FALSE(parse_cpu_line("cpu  1 2 3").has_value());
    EXPECT_FALSE(parse_cpu_line("cpu  -1 2 3 4").has_value());
}

TEST(CpuUsage, HalfBusy) {
    CpuTimes prev{100, 0, 0, 100, 0, 0, 0, 0};
    CpuTimes cur{150, 0, 0, 150, 0, 0, 0, 0};  // +50 busy, +50 idle
    EXPECT_DOUBLE_EQ(cpu_usage_percent(prev, cur), 50.0);
}

TEST(CpuUsage, IowaitCountsAsIdle) {
    CpuTimes prev{};
    CpuTimes cur{};
    cur.user = 25;
    cur.iowait = 75;
    EXPECT_DOUBLE_EQ(cpu_usage_percent(prev, cur), 25.0);
}

TEST(CpuUsage, NoChangeIsZero) {
    CpuTimes t{1, 2, 3, 4, 5, 6, 7, 8};
    EXPECT_DOUBLE_EQ(cpu_usage_percent(t, t), 0.0);
}

TEST(CpuUsage, CountersGoingBackwardsIsZero) {
    CpuTimes prev{1000, 0, 0, 1000, 0, 0, 0, 0};
    CpuTimes cur{10, 0, 0, 10, 0, 0, 0, 0};
    EXPECT_DOUBLE_EQ(cpu_usage_percent(prev, cur), 0.0);
}

TEST(ParseMeminfo, ReadsTotalAndAvailable) {
    std::istringstream in(
        "MemTotal:        8216304 kB\n"
        "MemFree:         7944272 kB\n"
        "MemAvailable:    7900452 kB\n"
        "Buffers:            1234 kB\n");
    auto m = parse_meminfo(in);
    ASSERT_TRUE(m.has_value());
    EXPECT_EQ(m->total_kb, 8216304u);
    EXPECT_EQ(m->available_kb, 7900452u);
    EXPECT_EQ(m->used_kb(), 8216304u - 7900452u);
}

TEST(ParseMeminfo, MissingAvailableFails) {
    std::istringstream in("MemTotal: 100 kB\nMemFree: 50 kB\n");
    EXPECT_FALSE(parse_meminfo(in).has_value());
}

TEST(ParseMeminfo, EmptyInputFails) {
    std::istringstream in("");
    EXPECT_FALSE(parse_meminfo(in).has_value());
}

TEST(Readers, MissingFileReturnsNullopt) {
    EXPECT_FALSE(read_cpu_times("/nonexistent/stat").has_value());
    EXPECT_FALSE(read_meminfo("/nonexistent/meminfo").has_value());
}

TEST(Readers, ReadsFromInjectedFile) {
    const std::string path = ::testing::TempDir() + "fake_stat";
    {
        std::ofstream f(path);
        f << "cpu  1 2 3 4 5 6 7 8 0 0\ncpu0 1 2 3 4 5 6 7 8 0 0\n";
    }
    auto t = read_cpu_times(path);
    std::remove(path.c_str());

    ASSERT_TRUE(t.has_value());
    EXPECT_EQ(t->steal, 8u);
}