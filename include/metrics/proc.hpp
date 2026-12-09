#pragma once
#include <cstdint>
#include <optional>
#include <string_view>
#include <istream>
#include <string>

namespace metrics {

struct CpuTimes {
    std::uint64_t user = 0;
    std::uint64_t nice = 0;
    std::uint64_t system = 0;
    std::uint64_t idle = 0;
    std::uint64_t iowait = 0;
    std::uint64_t irq = 0;
    std::uint64_t softirq = 0;
    std::uint64_t steal = 0;

    std::uint64_t total()const {
        return user + nice + system + idle + iowait + irq + softirq + steal;
    }
    std::uint64_t idle_total() const { 
        return idle + iowait;
    }
};

struct MemInfo {
    std::uint64_t total_kb = 0;
    std::uint64_t available_kb = 0;

    std::uint64_t used_kb() const {
        return total_kb >= available_kb ? total_kb - available_kb : 0;
    }
};

// Parses a line like "cpu  1483 0 243 12557 63 0 12 21 0 0"
std::optional<CpuTimes> parse_cpu_line(std::string_view line);

// CPU usage in percent between two samples, 0..100
double cpu_usage_percent(const CpuTimes& prev, const CpuTimes& cur);

// Reads /proc/meminfo-formatted text
std::optional<MemInfo> parse_meminfo(std::istream& in);

// Readers: thin wrappers around the parsers; path is injectable for tests
std::optional<CpuTimes> read_cpu_times(const std::string& path = "/proc/stat");
std::optional<MemInfo> read_meminfo(const std::string& path = "/proc/meminfo");

} // namespace metrics