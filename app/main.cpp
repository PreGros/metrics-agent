#include "metrics/logger.hpp"
#include "metrics/proc.hpp"
#include "metrics/ring_buffer.hpp"

#include <algorithm>
#include <chrono>
#include <csignal>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <sstream>
#include <string>
#include <thread>

namespace {

// Only async-signal-safe work in the handler: set a flag, nothing else.
// The main loop notices it and shuts down normally, so destructors run.
volatile std::sig_atomic_t g_stop = 0;

void on_signal(int) { g_stop = 1; }

struct Options {
    int interval_ms = 1000;
    int count = 0;  // 0 = run until Ctrl+C
    std::size_t window = 60;
};

void usage(const char* prog) {
    std::cerr << "Usage: " << prog << " [--interval-ms N] [--count N] [--window N]\n";
}

bool parse_int(const char* s, int& out) {
    char* end = nullptr;
    long v = std::strtol(s, &end, 10);
    if (end == s || *end != '\0' || v < 0 || v > 1'000'000) return false;
    out = static_cast<int>(v);
    return true;
}

bool parse_args(int argc, char** argv, Options& opt) {
    for (int i = 1; i < argc; ++i) {
        const bool has_value = i + 1 < argc;
        int value = 0;
        if (std::strcmp(argv[i], "--interval-ms") == 0 && has_value && parse_int(argv[++i], value) && value > 0) {
            opt.interval_ms = value;
        } else if (std::strcmp(argv[i], "--count") == 0 && has_value && parse_int(argv[++i], value)) {
            opt.count = value;
        } else if (std::strcmp(argv[i], "--window") == 0 && has_value && parse_int(argv[++i], value) && value > 0) {
            opt.window = static_cast<std::size_t>(value);
        } else {
            return false;
        }
    }
    return true;
}

// Sleeps in small steps so Ctrl+C is handled quickly even with long intervals.
void interruptible_sleep(std::chrono::milliseconds total) {
    using namespace std::chrono;
    const auto deadline = steady_clock::now() + total;
    while (!g_stop && steady_clock::now() < deadline) {
        std::this_thread::sleep_for(std::min<milliseconds>(milliseconds(100),
            duration_cast<milliseconds>(deadline - steady_clock::now())));
    }
}

struct Sample {
    double cpu_percent = 0.0;
    double mem_percent = 0.0;
};

}  // namespace

int main(int argc, char** argv) {
    Options opt;
    if (!parse_args(argc, argv, opt)) {
        usage(argv[0]);
        return EXIT_FAILURE;
    }

    std::signal(SIGINT, on_signal);
    std::signal(SIGTERM, on_signal);

    metrics::Logger logger(std::cerr);
    metrics::RingBuffer<Sample> history(opt.window);

    auto prev_cpu = metrics::read_cpu_times();
    if (!prev_cpu) {
        logger.log(metrics::LogLevel::Error, "Cannot read /proc/stat");
        return EXIT_FAILURE;
    }
    logger.log(metrics::LogLevel::Info, "metrics agent started");

    int collected = 0;
    while (!g_stop && (opt.count == 0 || collected < opt.count)) {
        interruptible_sleep(std::chrono::milliseconds(opt.interval_ms));
        if (g_stop) break;

        auto cur_cpu = metrics::read_cpu_times();
        auto mem = metrics::read_meminfo();
        if (!cur_cpu || !mem || mem->total_kb == 0) {
            logger.log(metrics::LogLevel::Warn, "Failed to read /proc, skipping sample");
            continue;
        }

        Sample s;
        s.cpu_percent = metrics::cpu_usage_percent(*prev_cpu, *cur_cpu);
        s.mem_percent = 100.0 * static_cast<double>(mem->used_kb()) /
                        static_cast<double>(mem->total_kb);
        prev_cpu = cur_cpu;
        history.push(s);
        ++collected;

        // Data goes to stdout, diagnostics to stderr, so output can be piped.
        std::cout << "cpu=" << s.cpu_percent << "% mem=" << s.mem_percent
                  << "% used_kb=" << mem->used_kb() << '\n' << std::flush;
    }

    // Summary over the retained window.
    const auto samples = history.snapshot();
    if (!samples.empty()) {
        double cpu_sum = 0.0, cpu_max = 0.0;
        for (const auto& s : samples) {
            cpu_sum += s.cpu_percent;
            cpu_max = std::max(cpu_max, s.cpu_percent);
        }
        std::ostringstream msg;
        msg << "last " << samples.size() << " samples: cpu avg="
            << cpu_sum / static_cast<double>(samples.size()) << "% max=" << cpu_max << '%';
        logger.log(metrics::LogLevel::Info, msg.str());
    }

    logger.log(metrics::LogLevel::Info, "metrics agent stopped");
    return EXIT_SUCCESS;
}