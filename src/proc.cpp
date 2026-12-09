#include "metrics/proc.hpp"
#include <charconv>
#include <fstream>

namespace metrics {

namespace {

// Skips spaces, then parses one unsigned number
bool next_u64(std::string_view& s, std::uint64_t& out) {
    std::size_t pos = s.find_first_not_of(' ');
    if (pos == std::string_view::npos) return false;
    s.remove_prefix(pos);

    const char* begin = s.data();
    const char* end = s.data() + s.size();
    auto [ptr, ec] = std::from_chars(begin, end, out); // ptr points to first char not parsed, ec contains error code 
    if (ec != std::errc{}) return false;

    // atoi/stoi silently return 0
    s.remove_prefix(static_cast<std::size_t>(ptr - begin)); // removes already parsed characters from s, statics cast -> pointer subtraction returns a signed integer, remove_prefix() expects unsigned int
    return true;
}

} // namespace

std::optional<CpuTimes> parse_cpu_line(std::string_view line) {
    constexpr std::string_view prefix = "cpu ";
    if (line.substr(0, prefix.size()) != prefix) return std::nullopt;
    line.remove_prefix(prefix.size());

    CpuTimes t;
    std::uint64_t* fields[] = {
        &t.user,
        &t.nice,
        &t.system,
        &t.idle,
        &t.iowait,
        &t.irq,
        &t.softirq,
        &t.steal
    };

    std::size_t parsed = 0;
    for (std::uint64_t* field : fields) {
        if (!next_u64(line, *field)) break;
        ++parsed;
    }
    if (parsed < 4) return std::nullopt;
    return t;
}

double cpu_usage_percent(const CpuTimes& prev, const CpuTimes& cur) {
    const std::uint64_t prev_total = prev.total();
    const std::uint64_t cur_total = cur.total();
    if (cur_total <= prev_total) return 0.0; // no time passed or counter reset

    const std::uint64_t total_delta = cur_total - prev_total;
    const std::uint64_t prev_idle = prev.idle_total();
    const std::uint64_t cur_idle = cur.idle_total();
    const std::uint64_t idle_delta = cur_idle > prev_idle ? cur_idle - prev_idle : 0;

    if (idle_delta >= total_delta) return 0.0;
    return 100.0 * static_cast<double>(total_delta - idle_delta) /
        static_cast<double>(total_delta);
}

std::optional<MemInfo> parse_meminfo(std::istream& in) {
    MemInfo info;
    bool has_total = false;
    bool has_available = false;

    std::string line;
    while (std::getline(in, line) && !(has_total && has_available)) { // stops early once both values are found
        std::string_view view = line; // only valid while line holds this content, no copy
        std::size_t colon = view.find(':');
        if (colon == std::string_view::npos) continue;

        std::string_view key = view.substr(0, colon);
        std::string_view rest = view.substr(colon + 1);

        if (key == "MemTotal") {
            has_total = next_u64(rest, info.total_kb);
        } else if (key == "MemAvailable") {
            has_available = next_u64(rest, info.available_kb);
        }
    }

    if (!has_total || !has_available) return std::nullopt;
    return info;
}

std::optional<CpuTimes> read_cpu_times(const std::string& path) {
    std::ifstream file(path);
    if (!file) return std::nullopt;

    std::string first_line;
    if (!std::getline(file, first_line)) return std::nullopt;
    return parse_cpu_line(first_line);
}

std::optional<MemInfo> read_meminfo(const std::string& path) {
    std::ifstream file(path);
    if (!file) return std::nullopt;
    return parse_meminfo(file);
}

} // namespace metrics