# metrics-agent

[![CI](https://github.com/PreGros/metrics-agent/actions/workflows/ci.yml/badge.svg)](https://github.com/PreGros/metrics-agent/actions/workflows/ci.yml)

Lightweight C++17 metrics agent for Linux. It samples CPU and memory usage from `/proc`, keeps a bounded history in a ring buffer and logs a summary on shutdown. Unit-tested with GoogleTest; GitHub Actions CI runs the tests with gcc, clang + ASan/UBSan and clang + TSan on every push.

## Build and run

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug
cmake --build build -j
ctest --test-dir build --output-on-failure

./build/metricsd --interval-ms 1000 --count 10 --window 60
```

| Option | Default | Meaning |
|---|---|---|
| `--interval-ms N` | 1000 | time between samples |
| `--count N` | 0 | number of samples, 0 = run until Ctrl+C |
| `--window N` | 60 | how many recent samples are kept for the summary |

Samples go to stdout, logs to stderr.

## Design

| Component | File | Notes |
|---|---|---|
| `Logger` | `include/metrics/logger.hpp` | Thread-safe (mutex), level filter, output stream injected so tests can capture it. |
| `RingBuffer<T>` | `include/metrics/ring_buffer.hpp` | Fixed capacity, overwrites oldest, `snapshot()` returns oldest to newest. Not thread-safe by design. |
| `/proc` collectors | `include/metrics/proc.hpp` | Pure parsers (`parse_cpu_line`, `parse_meminfo`) separated from file I/O, unit-tested on fixed strings. Readers take the file path as a parameter (default: real `/proc` file). |
| Agent | `app/main.cpp` | Sampling loop; signal handler only sets a `sig_atomic_t` flag, the loop shuts down normally so destructors run. |

## Tests

25 GoogleTest cases covering the logger, ring buffer wrap-around, CPU line parsing, CPU usage edge cases, meminfo parsing and file readers.