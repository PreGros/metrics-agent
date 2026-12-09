#include "metrics/proc.hpp"
#include <charconv>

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

} // namespace metrics