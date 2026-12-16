# xtd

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
* [On Linux, with CMake](#on-linux-with-cmake)
* [On Windows, with Visual Studio](#on-windows-with-visual-studio)
* [On Windows, with CMake](#on-windows-with-cmake)
* [Use xtd in your own project](#use-xtd-in-your-own-project)

### Dependencies

| | Linux | Windows |
|---|---|---|
| **Compiler** (C++23) | GCC 14+ or Clang 18+ (with libstdc++ 14+) | Visual Studio 2026, **Desktop development with C++** workload |
| **Build tools** | CMake 3.25+ and GNU Make | Included in Visual Studio |
| **libcurl** (optional) | Development package; lets the OpenTelemetry log sink use `https` | Only with the CMake build |
| **lcov** (optional) | Only for the coverage report | Not used |

Without libcurl, the OpenTelemetry sink uses plain sockets (`http` only). Catch2 (tests) and
nanobench (benchmarks) are already in [`third_party`](third_party).

### On Linux, with CMake

Run every command from the repository folder.

#### 1. Configure

CMake reads the project and creates the Makefiles. Do this once; you only repeat it
to switch to another preset.

```bash
cmake --preset linux-gcc-release
```

A **preset** is a ready-made configuration, which picks the compiler and Debug or Release:

| Preset | Compiler | Use it to | Programs go to |
|---|---|---|---|
| `linux-gcc-debug` | GCC | debug | `build/linux-gcc/bin/Debug/` |
| `linux-gcc-release` | GCC | run at full speed | `build/linux-gcc/bin/Release/` |
| `linux-clang-debug` | Clang | debug | `build/linux-clang/bin/Debug/` |
| `linux-clang-release` | Clang | run at full speed | `build/linux-clang/bin/Release/` |
| `linux-gcc-coverage` | GCC | measure test coverage | `build/linux-gcc-coverage/bin/` |

#### 2. Build

```bash
cmake --build --preset linux-gcc-release -j "$(nproc)"
```

`-j "$(nproc)"` uses every CPU core. After changing the code, run only this step again;
it recompiles just what changed.

To build a single program, add `--target` with its name: `tests`, `benchmarks`, `channels`,
`chat`, `pipelines` or `stdin`.

```bash
cmake --build --preset linux-gcc-release -j "$(nproc)" --target chat
```

#### 3. Run

The programs are ordinary executables in the folder from the table above:

```bash
ls build/linux-gcc/bin/Release
build/linux-gcc/bin/Release/channels bounded     # sample: producers and consumers
build/linux-gcc/bin/Release/pipelines            # sample: streaming and parsing
build/linux-gcc/bin/Release/stdin                # sample: type lines; an empty line exits
build/linux-gcc/bin/Release/chat 9090            # sample: chat server; Enter stops it
```

To try the chat, leave it running and connect from a second terminal with `nc localhost 9090`.

#### 4. Run the tests

```bash
ctest --preset linux-gcc-release                 # every test
ctest --preset linux-gcc-release -R channels     # only the channels suite
```

It should end with `100% tests passed`.

#### Debug build

Use the `linux-gcc-debug` preset in the same commands:

```bash
cmake --preset linux-gcc-debug
cmake --build --preset linux-gcc-debug -j "$(nproc)"
gdb build/linux-gcc/bin/Debug/tests
```

#### Shortcuts

These scripts configure, build and run in one step:

```bash
./scripts/run_tests.sh                           # tests, Debug
./scripts/run_tests.sh --release --lib=channels  # one suite, Release
./scripts/run_benchmarks.sh --lib=channels       # one benchmark, Release
```

#### Start over

Everything generated is inside `build/`. If something looks broken, delete it and go back to step 1:

```bash
rm -rf build
```

### On Windows, with Visual Studio

This is the easiest way on Windows. No CMake commands are needed.

1. Clone the repository and open **`xtd.slnx`**.
2. Choose **Debug** or **Release** in the toolbar.
3. Build everything with **Build > Build Solution** (Ctrl+Shift+B).
4. In Solution Explorer, right-click `tests`, `benchmarks` or a sample, choose
   **Set as Startup Project**, and press **Ctrl+F5** to run it or **F5** to debug it.

The `channels` sample needs an argument: right-click the project > **Properties > Debugging >
Command Arguments**, and type `bounded`.

The same solution can be built from any PowerShell terminal:

```powershell
.\scripts\build.ps1 --release                           # build everything
.\scripts\build.ps1 chat --release                      # build one project
.\build\windows\bin\Release\channels.exe bounded        # run a sample
.\scripts\run_tests.ps1 --release                       # build and run the tests
.\scripts\run_benchmarks.ps1 --lib=channels             # build and run one benchmark
```

Programs go to `build\windows\bin\Debug\` or `build\windows\bin\Release\`.

### On Windows, with CMake

You don't need this to work on xtd, but the same CMake steps work on Windows.

1. In the Start menu, open **x64 Native Tools Command Prompt for VS**. A normal terminal doesn't
   find `cmake` or the compiler, and the "Developer" prompts target 32-bit by default.
2. Go to the repository folder, for example `cd /d C:\dev\xtd`.
3. Configure, build, test and run a sample:

```bat
cmake --preset windows-msvc-release
cmake --build --preset windows-msvc-release
ctest --preset windows-msvc-release
build\windows-msvc-release\bin\channels.exe bounded
```

For a Debug build, use `windows-msvc-debug` instead.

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
Current recorded output: [benchmarks/results/linux/channels.md](benchmarks/results/linux/channels.md)

### Pipeline Benchmark

The pipeline benchmark transfers data between a writer and a background reader using these write sizes:

* 1 KiB
* 2 KiB
* 4 KiB
* 8 KiB
* 16 KiB
* 32 KiB

Source: [benchmarks/pipelines.cpp](benchmarks/pipelines.cpp)  
Recorded output: [benchmarks/results/linux/pipelines.md](benchmarks/results/linux/pipelines.md)

Existing pipeline and memory-pool reports may include historical results for
allocator choices that have since been removed. Re-run the benchmarks to update them.
Results are stored per platform in `benchmarks/results/linux/` and `benchmarks/results/windows/`.
The `run_benchmarks` scripts build the single `benchmarks` executable in Release and run the selected benchmarks, writing the results there. They never commit or push; review and commit the results yourself:

```bash
./scripts/run_benchmarks.sh                             # Linux: every benchmark
./scripts/run_benchmarks.sh --lib=channels              # Linux: one benchmark
./scripts/run_benchmarks.sh --lib=channels,pipelines    # Linux: several benchmarks
```

```powershell
.\scripts\run_benchmarks.ps1                            # Windows
.\scripts\run_benchmarks.ps1 --lib=channels
```

Available benchmarks: `channels`, `concurrent_cache`, `memory_pools`, `pipelines`.

Benchmark results are machine- and configuration-dependent. Review the machine specification and stability warnings included in each output file before comparing results.

## Tests and CI

Channel, pipeline, concurrent cache, and logging tests are available under [`tests`](tests).

The `run_tests` scripts build the tests (Debug by default, or Release with `--release`) and run all or selected suites:

```bash
./scripts/run_tests.sh                             # Linux: every suite
./scripts/run_tests.sh --lib=channels,pipelines    # Linux: selected suites
./scripts/run_tests.sh --release                   # Linux: Release build (faster stress tests)
```

On Windows, use `.\scripts\run_tests.ps1` with the same options.

Available suites: `channels`, `concurrent_cache`, `logging`, `pipelines`. The scripts exit with a non-zero code when a test fails.
JUnit reports are written to `build/linux-gcc/test-results/` or `build\windows\test-results\`.

To run the tests with CMake commands instead, see [Run the tests](#4-run-the-tests).

Generate an HTML coverage report on Linux with GCC (needs lcov):

```bash
cmake --preset linux-gcc-coverage
cmake --build --preset linux-gcc-coverage -j "$(nproc)"
cmake --build --preset linux-gcc-coverage --target coverage
```

Open `build/linux-gcc-coverage/coverage/html/index.html` in a browser.

The [GitHub Actions workflow](.github/workflows/tests-and-coverage.yml) runs on pushes and pull requests to `main`, or manually. Two hosted-runner jobs configure, build, test Release and run benchmarks on Windows (MSVC) and Ubuntu 26.04 (GCC 15); only the OTEL service runs in Docker. The Linux job also generates coverage. After both jobs finish, CI combines the Windows and Linux Release JUnit results in one report and deploys successful Linux coverage reports from `main` to GitHub Pages. Benchmark results are available as platform-specific workflow artifacts. The repository's Pages source must be set to GitHub Actions.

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

Suggested next step: run the existing tests under sanitizers before expanding the compiler matrix.

* [x] Channel unit tests.
* [x] Pipeline unit tests.
* [x] GCC 15 CI for tests and benchmarks.
* [ ] Increase unit-test coverage for edge cases and failure paths.
* [ ] Add deterministic concurrency stress tests.
* [ ] Add fuzz testing for segmented parsing and position validation.
* [ ] Add Thread Sanitizer CI.
* [ ] Add Address Sanitizer CI.
* [ ] Add Undefined Behavior Sanitizer CI.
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