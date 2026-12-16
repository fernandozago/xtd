# xtd

[![msvc](https://img.shields.io/github/check-runs/fernandozago/xtd/main?nameFilter=Build%20msvc&label=msvc)](https://github.com/fernandozago/xtd/actions/workflows/tests-and-coverage.yml?query=branch%3Amain)
[![clang](https://img.shields.io/github/check-runs/fernandozago/xtd/main?nameFilter=Build%20clang&label=clang)](https://github.com/fernandozago/xtd/actions/workflows/tests-and-coverage.yml?query=branch%3Amain)
[![gcc](https://img.shields.io/github/check-runs/fernandozago/xtd/main?nameFilter=Build%20gcc&label=gcc)](https://github.com/fernandozago/xtd/actions/workflows/tests-and-coverage.yml?query=branch%3Amain)

A header-only C++23 concurrency library in the `xtd` namespace.

`xtd` currently provides four complementary primitives:

| Primitive | Purpose | Documentation |
|---|---|---|
| `xtd::channel<T>` | Thread-safe, message-oriented producer/consumer communication | [Channel API reference](docs/channels.md) |
| `xtd::pipeline` | Byte-oriented streaming, incremental parsing, and backpressure | [Pipeline API reference](docs/pipelines.md) |
| `xtd::concurrent_cache<K, V>` | Thread-safe key/value cache with TTL and stampede protection | [Concurrent Cache API reference](docs/concurrent_cache.md) |
| `xtd::logger` | Asynchronous logger with console, file and OpenTelemetry sinks | [Logging API reference](docs/logging.md) |

## Features

### Channel

* Bounded and unbounded channels.
* Multi-producer, multi-consumer access.
* FIFO ordering by successful enqueue order.
* Blocking `push`, `emplace`, and `read` operations.
* Non-blocking `try_push`, `try_emplace`, and `try_read` operations.
* Range-based consumption with `read_all()` (`std::generator`) and `wait_to_read()`.
* Cooperative cancellation through `std::stop_token`.
* Graceful writer completion while preserving buffered values.
* Backpressure for bounded channels.
* In-place construction with `emplace`.
* Copyable and move-only value support.
* Synchronized backlog inspection through `reader.size()`.

See the complete [Channel API reference](docs/channels.md).

### Pipeline

* Single logical writer and single logical reader with concurrent execution.
* Configurable fixed-size segments.
* Pause and resume thresholds for writer backpressure.
* Incremental writes, including writes larger than the pause threshold.
* Cancellation-aware reads and writes through `std::stop_token`.
* `read()` and `read_at_least()` operations.
* Explicit consumed and examined positions through `advance()`.
* Non-owning segmented byte views without flattening the complete buffer.
* Slicing, searching, copying, and string conversion across segment boundaries.
* In-place slicing overloads for incremental parser-style mutation.
* End-relative byte indexing via `xtd::from_end`.
* Internal fixed-buffer pooling for steady-state reuse.
* Completion semantics for both reader and writer endpoints.
* File and socket ingestion helpers through `xtd::pipe_utils`.

See the complete [Pipeline API reference](docs/pipelines.md).

### Concurrent Cache

* Sharded `std::shared_mutex` design for scalable concurrent access.
* Values stored as `std::shared_ptr<const T>` — callers retain ownership past eviction.
* Optional per-entry TTL with a pluggable clock.
* Lazy expiration on access plus explicit `purge_expired()` sweep.
* Stampede protection in `get_or_create`: only one thread runs the factory per miss.
* Factory exceptions propagated to all waiting threads.
* In-place construction via variadic `insert_or_assign`.
* Configurable shard count for tuning contention versus memory.
* Custom hash, equality, and clock template parameters.

See the complete [Concurrent Cache API reference](docs/concurrent_cache.md).

### Logging

* Asynchronous logging: call sites only queue a message, a worker thread formats and writes it.
* `LOG_TRACE` ... `LOG_FATAL` macros, plus `*_EX` variants that record an exception.
* Console (ANSI colors), file and OpenTelemetry (OTLP/HTTP JSON) sinks, each with its own minimum level.
* Native socket or libcurl transport for OpenTelemetry (`https` with libcurl).
* Custom sinks by deriving from `xtd::log_sink`.

See the complete [Logging API reference](docs/logging.md).

# Contributing

If you enjoy modern C++, concurrency, or simply like building high-quality libraries, you're welcome here.

This project is still evolving, and there are plenty of opportunities to make it better—whether that's improving the implementation, optimizing performance, expanding the documentation, fixing bugs, or creating practical examples.

Contributions of every size are appreciated.

Even if you're not sure your contribution is valuable, open an issue or start a discussion. Fresh perspectives often lead to the best improvements.

If this project interests you, feel free to fork it, experiment, and submit a pull request. We'd love to see what you build with **xtd**.

---

## Build and run

xtd is **header-only**: there is no library to compile. What you build here are the
programs that use it (tests, samples and benchmarks).

* [Dependencies](#dependencies)
* [Commands](#commands): build, test, coverage and run
* [With Visual Studio](#with-visual-studio)
* [Use xtd in your own project](#use-xtd-in-your-own-project)

### Dependencies

| | Linux | Windows |
|---|---|---|
| **Compiler** (C++23) | GCC 14+ or Clang 18+ (with libstdc++ 14+) | Visual Studio 2026, **Desktop development with C++** workload |
| **Build tools** | CMake 3.25+ and GNU Make | Included in Visual Studio |
| **libcurl** (optional) | Development package; lets the OpenTelemetry log sink use `https` | Only with the CMake build |
| **lcov** (optional) | Only for the coverage reports; the Clang one also needs `llvm` | Not used |

Without libcurl, the OpenTelemetry sink uses plain sockets (`http` only). Catch2 (tests) and
nanobench (benchmarks) are already in [`third_party`](third_party).

### Commands

Run them from the repository folder. On Windows, use the **x64 Native Tools Command Prompt for
VS** (in the Start menu), or [Visual Studio](#with-visual-studio) instead of CMake.

#### Build everything

Tests, benchmarks and all the samples:

```bash
# Linux
cmake --workflow gcc-release
cmake --workflow gcc-debug
cmake --workflow clang-release
cmake --workflow clang-debug

# Windows
cmake --workflow msvc-release
cmake --workflow msvc-debug
```

Run the command again after changing the code; it recompiles only what changed.

#### Build and run every test

```bash
# Linux
cmake --workflow gcc-tests-run
cmake --workflow clang-tests-run

# Windows
cmake --workflow msvc-tests-run
```

#### Build and run every benchmark

```bash
# Linux
cmake --workflow gcc-benchmarks-run
cmake --workflow clang-benchmarks-run

# Windows
cmake --workflow msvc-benchmarks-run
```

This also [saves the results](#benchmarks).

#### Build, run the tests and create the coverage report

```bash
# Linux
cmake --workflow gcc-coverage-run
cmake --workflow clang-coverage-run
```

Open `build/gcc-coverage/coverage/html/index.html` or
`build/clang-coverage/coverage/html/index.html` in a browser.

#### Find hidden bugs with sanitizers

```bash
# Linux
cmake --workflow clang-tsan-run    # data races between threads
cmake --workflow clang-asan-run    # memory errors and undefined behavior
```

These run every test with extra checks added by the compiler. If they find a problem, the test
fails and the output shows the lines involved.

#### Run a program

Build everything first, then go to the folder of that build:

| Built with | Programs |
|---|---|
| `gcc-release`, `gcc-debug` | `build/gcc/release/bin`, `build/gcc/debug/bin` |
| `clang-release`, `clang-debug` | `build/clang/release/bin`, `build/clang/debug/bin` |
| `msvc-release`, `msvc-debug` | `build\msvc\release\bin`, `build\msvc\debug\bin` |
| `xtd.slnx` (Visual Studio) | `build\VisualStudio\release\bin`, `build\VisualStudio\debug\bin` |

For example, on Linux (on Windows, type `tests.exe` instead of `./tests`, and so on):

```bash
cd build/gcc/release/bin
```

| Program | Run | What it does |
|---|---|---|
| Tests | `./tests` | Every test; `./tests --lib=channels` runs one suite |
| Benchmarks | `./benchmarks` | Every benchmark; `./benchmarks --lib=channels` runs one |
| Channels sample | `./channels bounded` | Several producers and consumers; also accepts `unbounded` |
| Pipelines sample | `./pipelines` | Streams bytes and parses lines |
| Stdin sample | `./stdin` | Echoes what you type; an empty line exits |
| Chat sample | `./chat 9090` | Chat server; connect with `nc localhost 9090`, press Enter to stop it |

#### Other

* **Show every workflow name:** `cmake --workflow --list-presets`
* **Start over:** delete the `build` folder and build again.
* **Compile more or fewer files at a time** (the default is 8):
  `CMAKE_BUILD_PARALLEL_LEVEL=2 cmake --workflow gcc-release`
* **An older CMake rejects the command:** write `cmake --workflow --preset gcc-release`.

### With Visual Studio

The easiest way on Windows. No CMake commands are needed.

1. Open **`xtd.slnx`**.
2. Choose **Debug** or **Release** in the toolbar.
3. Build everything with **Build > Build Solution** (Ctrl+Shift+B).
4. In Solution Explorer, right-click `tests`, `benchmarks` or a sample, choose
   **Set as Startup Project**, and press **Ctrl+F5** to run it or **F5** to debug it.

The `channels` sample needs an argument: right-click the project > **Properties > Debugging >
Command Arguments**, and type `bounded`.

### Use xtd in your own project

A complete example with CMake. Put xtd inside your project folder:

```text
my_app/
├── CMakeLists.txt
├── main.cpp
└── xtd/              (this repository)
```

`CMakeLists.txt`:

```cmake
cmake_minimum_required(VERSION 3.25)
project(my_app LANGUAGES CXX)

add_subdirectory(xtd)

add_executable(my_app main.cpp)
target_link_libraries(my_app PRIVATE xtd::xtd)
```

`main.cpp`:

```cpp
#include <xtd/channels.h>

#include <print>
#include <thread>

int main()
{
    xtd::channel<int> channel(10);

    std::jthread producer([&channel] {
        xtd::channel_writer writer(channel);
        for (int i = 1; i <= 3; ++i) (void)writer.push(i);
        writer.complete();
    });

    xtd::channel_reader reader(channel);
    for (int value : reader.read_all()) std::println("received {}", value);
}
```

Build and run it from `my_app`:

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build
./build/my_app
```

`xtd::xtd` sets the include path, C++23 and the required compiler flags for you. Without CMake:

* **Visual Studio:** import `msbuild\xtd.props` in your `.vcxproj`
  ([how](docs/building.md#using-xtd-in-another-project)).
* **Command line:** `g++ -std=c++23 -pthread -I<path-to-xtd>/include main.cpp -o my_app`

More details (project layout, CMake options, adding files, troubleshooting) are in
[docs/building.md](docs/building.md).

## Samples

Each sample has its own `samples/<name>/` folder and is built as a program called `<name>`.
See [Build and run](#build-and-run) for where the programs are.

| Sample | Demonstrates | Run |
|---|---|---|
| [channels.cpp](samples/channels/channels.cpp) | Bounded or unbounded channels, multiple writers and readers, `emplace`, completion, and backlog validation | `channels bounded` |
| [pipelines.cpp](samples/pipelines/pipelines.cpp) | Concurrent byte production, newline-delimited parsing, segmented reads, and backpressure | `pipelines` |
| [stdin.cpp](samples/stdin/stdin.cpp) | Inter-thread console communication using a pipeline, with the main thread consuming data | `stdin` |
| [Simple Chat Server](samples/chat/chat.md) | A terminal-based TCP chat server with multiple clients and `/name` support | `chat [port]` |

OS-specific code lives in [`include/xtd/platform.h`](include/xtd/platform.h) (files, sockets, time, process, console and thread helpers for POSIX and Win32).

## Benchmarks

The benchmarks use [nanobench](https://github.com/martinus/nanobench) and record machine information together with throughput results.

### Channel Benchmark

The channel benchmark covers:

* Single-thread bounded channel.
* Single-thread unbounded channel.
* Multi-thread bounded channel with background consumers.
* Multi-thread unbounded channel with background consumers.

Source: [benchmarks/channels.cpp](benchmarks/channels.cpp)  
Current recorded output: [benchmarks/results/gcc/channels.md](benchmarks/results/gcc/channels.md)

### Pipeline Benchmark

The pipeline benchmark transfers data between a writer and a background reader using these write sizes:

* 1 KiB
* 2 KiB
* 4 KiB
* 8 KiB
* 16 KiB
* 32 KiB

Source: [benchmarks/pipelines.cpp](benchmarks/pipelines.cpp)  
Recorded output: [benchmarks/results/gcc/pipelines.md](benchmarks/results/gcc/pipelines.md)

Existing pipeline and memory-pool reports may include historical results for
allocator choices that have since been removed. Re-run the benchmarks to update them.
Results are stored per compiler, in `benchmarks/results/<gcc|clang|msvc>/`.

See [Commands](#commands) to run every benchmark. To run only some, build in Release and call the
program directly:

```bash
build/gcc/release/bin/benchmarks --lib=channels              # one benchmark
build/gcc/release/bin/benchmarks --lib=channels,pipelines    # several benchmarks
```

The results are printed on the screen and saved to `benchmarks/results/<gcc|clang|msvc>/<name>.md`,
replacing the previous ones. Debug builds only print them.

Available benchmarks: `channels`, `concurrent_cache`, `memory_pools`, `pipelines`.

Benchmark results are machine- and configuration-dependent. Review the machine specification and stability warnings included in each output file before comparing results.

## Tests and CI

Channel, pipeline, concurrent cache, and logging tests are available under [`tests`](tests).

See [Commands](#commands) to run every test or create the coverage report. To run only some
suites, build and call the program directly:

```bash
cmake --workflow gcc-release
build/gcc/release/bin/tests --lib=channels
build/gcc/release/bin/tests --lib=channels,pipelines
```

Available suites: `channels`, `concurrent_cache`, `logging`, `pipelines`. The exit code is non-zero when a test fails.

The [GitHub Actions workflow](.github/workflows/tests-and-coverage.yml) runs on pushes and pull requests to `main`, or manually. It has one job per compiler, and each one builds everything, then runs every test and benchmark in Release. The clang job also runs the tests with sanitizers, and the gcc job creates the coverage report:

| Job | Runs on | Commands |
|---|---|---|
| **Build msvc** | Windows Server 2025 | `msvc-release`, `msvc-tests-run`, `msvc-benchmarks-run` |
| **Build clang** | Ubuntu 26.04 | `clang-release`, `clang-tests-run`, `clang-benchmarks-run`, `clang-tsan-run`, `clang-asan-run` |
| **Build gcc** | Ubuntu 26.04 | `gcc-release`, `gcc-tests-run`, `gcc-benchmarks-run`, `gcc-coverage-run` |

CI then publishes the test results of the three compilers in one report and, on `main`, deploys the GCC coverage report to GitHub Pages. The benchmark results are only printed in the log of each job. The repository's Pages source must be set to GitHub Actions.

## Project TODO

### Documentation

Suggested next step: add a short ownership, lifetime, and synchronization diagram for each primitive.

* [x] Complete API documentation for all public types.
* [ ] Add an architecture overview.
* [ ] Explain important design decisions and trade-offs.
* [ ] Document common concurrency patterns.
* [ ] Document endpoint ownership and lifetime rules in the README.
* [ ] Add a migration and versioning policy.
* [ ] Expand benchmark methodology and reproducibility notes.
* [ ] More...

### Samples

Suggested next step: add one small real-world example for each primitive before adding larger demos.

* [x] Bounded and unbounded channel producer/consumer.
* [x] Multi-producer, multi-consumer channel.
* [x] Pipeline producer/consumer.
* [x] STDIN pipeline.
* [x] TCP chat server.
* [ ] Add a cancellable worker-pool channel example.
* [ ] Add a length-prefixed binary protocol parser.
* [ ] Add a pipeline file-processing example.
* [ ] Add a TCP echo or request/response pipeline example.
* [ ] More...

### Features

Suggested next step: improve operation results before adding larger abstractions, so cancellation, completion, full capacity, and errors can be distinguished cleanly.

* [x] Cooperative channel cancellation with `std::stop_token`.
* [x] Cooperative pipeline cancellation with `std::stop_token`.
* [x] Non-blocking channel operations.
* [x] Bounded-channel and pipeline backpressure.
* [x] In-place channel construction.
* [x] Segmented pipeline reads and parsing utilities.
* [ ] Add `std::stop_token` support to `pipe_utils`.
* [ ] Add timed channel send and receive operations.
* [ ] Add coroutine-friendly adapters.
* [ ] Add richer operation status types.
* [ ] Add additional pipeline parsing helpers or operators.
* [ ] Add an optional executor abstraction.
* [ ] Add configurable scheduling or wake-up strategies.
* [ ] Add more compile-time validation.
* [ ] More...

### Performance

Suggested next step: separate latency, throughput, contention, and allocation benchmarks so each optimization has a clear target.

* [x] Channel throughput benchmarks.
* [x] Bounded and unbounded channel comparisons.
* [x] Single-thread and multi-thread channel scenarios.
* [x] Pipeline throughput benchmarks across multiple write sizes.
* [x] Machine specification and stability warnings in benchmark output.
* [ ] Add producer and consumer scaling benchmarks.
* [ ] Add channel latency distribution benchmarks.
* [ ] Add pipeline frame-parsing benchmarks.
* [ ] Add allocation and peak-memory measurements.
* [ ] Publish cross-platform benchmark results.
* [ ] Compare against similar C++ libraries.
* [ ] Add long-running stress tests with millions of messages.
* [ ] Add automated regression thresholds.
* [ ] More...

### Quality

Suggested next step: add deterministic concurrency stress tests, and run them under the sanitizers too.

* [x] Channel unit tests.
* [x] Pipeline unit tests.
* [x] GCC, Clang and MSVC CI for the tests.
* [ ] Increase unit-test coverage for edge cases and failure paths.
* [ ] Add deterministic concurrency stress tests.
* [ ] Add fuzz testing for segmented parsing and position validation.
* [x] Add Thread Sanitizer CI.
* [x] Add Address Sanitizer CI.
* [x] Add Undefined Behavior Sanitizer CI.
* [ ] Add static analysis.
* [x] Add coverage reports.
* [ ] Add continuous benchmarking.
* [ ] More...

### Tooling

Suggested next step: publish a compiler support matrix from the CI results.

* [x] GitHub Actions workflow.
* [x] CMake build with presets (Linux/GCC and Clang, Windows/MSVC).
* [x] CMake interface target (`xtd::xtd`) and package installation (`find_package(xtd)`).
* [x] Visual Studio solution (`xtd.slnx`) with a check that keeps it in sync with CMake.
* [x] Windows and Linux CI matrix.
* [ ] Add a Conan package.
* [ ] Add a vcpkg port.
* [ ] Publish a compiler support matrix.
* [ ] Add release automation.
* [ ] More...

### Nice to Have

Suggested next step: prioritize contributor guidance and benchmark visualization before branding work.

* [ ] Add a contribution guide with local validation commands.
* [ ] Add interactive examples.
* [ ] Add more real-world demos.
* [ ] Add a benchmark dashboard.
* [ ] Add performance visualizations.
* [ ] Add a project website.
* [ ] Add a logo and basic branding.
* [ ] More...

## License

`xtd` is available under the [MIT License](LICENSE).