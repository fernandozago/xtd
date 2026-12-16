# Building xtd

xtd is header-only: to *use* it there is nothing to build (see
[Using xtd in another project](#using-xtd-in-another-project)). This page covers
building the tests, samples and benchmarks.

## Project layout

```text
xtd.slnx             Visual Studio solution
CMakeLists.txt       CMake build (Linux, CI and consumers of xtd::xtd)
CMakePresets.json    Ready-made CMake configurations
include/xtd/         The library: one header per component
tests/               Unit tests (Catch2); tests/<suite>.cpp, one executable
benchmarks/          Benchmarks (nanobench) and recorded results
samples/             One folder and one executable per sample
third_party/         Bundled Catch2 and nanobench
msbuild/             Property sheets shared by the Visual Studio projects
cmake/               CMake modules
docs/                This guide and the API references
docker_compose/      Local observability stacks
```

Each `.vcxproj` sits next to the sources it builds.

Dependencies between headers: `channels.h`, `concurrent_cache.h` and
`pipelines.h` need only the standard library. `logging.h` includes `channels.h`
and `platform.h`, plus libcurl when `XTD_OTEL_TRANSPORT_CURL` is defined.

## Commands

Run them from the repository folder. On Windows, use the **x64 Native Tools Command Prompt for
VS**, which puts CMake, Ninja and the 64-bit `cl.exe` on the PATH.

| | Linux, GCC | Linux, Clang | Windows, MSVC |
|---|---|---|---|
| **Build everything** | `gcc-release`, `gcc-debug` | `clang-release`, `clang-debug` | `msvc-release`, `msvc-debug` |
| **Build and run every test** | `gcc-tests-run` | `clang-tests-run` | `msvc-tests-run` |
| **Build and run every benchmark** | `gcc-benchmarks-run` | `clang-benchmarks-run` | `msvc-benchmarks-run` |
| **Tests and coverage report** | `gcc-coverage-run` | `clang-coverage-run` | |
| **Tests with sanitizers** | | `clang-tsan-run`, `clang-asan-run` | |

Each name is a CMake workflow, for example:

```bash
cmake --workflow gcc-release
```

The programs and intermediate files go to:

| Built with | Programs | Intermediate files |
|---|---|---|
| `gcc-*`, `clang-*`, `msvc-*` | `build/<gcc\|clang\|msvc>/<debug\|release>/bin/` | `build/<gcc\|clang\|msvc>/<debug\|release>/obj/` |
| `gcc-coverage-run`, `clang-coverage-run` | `build/<gcc\|clang>-coverage/` | The same folder |
| `clang-tsan-run`, `clang-asan-run` | `build/clang-<tsan\|asan>/bin/` | `build/clang-<tsan\|asan>/` |
| `xtd.slnx` | `build\VisualStudio\<debug\|release>\bin\` | `build\VisualStudio\<debug\|release>\obj\` |

To change an option or use a specific compiler version, configure and build yourself instead
of using a workflow. Changing the compiler needs a fresh build folder:

```bash
cmake --preset gcc-release -DCMAKE_CXX_COMPILER=g++-14
cmake --build --preset gcc-release
```

Auto-completion in editors that use clangd, such as VS Code, needs no setup: every CMake
build (except the coverage and sanitizer ones) updates `build/compile_commands.json`, and clangd finds it
there. It follows the last compiler and configuration you built. If the editor doesn't notice a change, restart
clangd (in VS Code: Ctrl+Shift+P > **clangd: Restart language server**).

## Visual Studio

1. Open `xtd.slnx`.
2. Choose Debug or Release and build (Ctrl+Shift+B).
3. Right-click `tests`, `benchmarks` or a sample > **Set as Startup Project** > F5.

## Requirements

* **Windows:** Visual Studio 2026 with the **Desktop development with C++** workload. Visual
  Studio 2022 17.14 or newer should also work; the projects use whichever toolset the
  installed version provides.
* **Linux:** CMake 3.25+, GNU Make and GCC 14+ or Clang 18+ (with libstdc++ 14+). libcurl is
  optional. The coverage reports need `lcov`, and the Clang one also needs `llvm`.

## Tests

The `*-tests-run` workflows build and run every test in Release, using the same build folder
as the `*-release` ones. They also check that the Visual Studio projects are up to date, and
write JUnit reports to `build/<gcc|clang|msvc>/test-results/`.

To choose what runs, build and call the `tests` program directly. It accepts `--lib` and any
Catch2 option:

```bash
build/gcc/release/bin/tests --lib=channels
build/gcc/release/bin/tests --lib=channels,pipelines
build/gcc/release/bin/tests --lib=pipelines --durations yes
```

The suites are `channels`, `concurrent_cache`, `logging` and `pipelines`. Use either `--lib`
or a Catch2 filter such as `"[pipeline]"`, not both.

The OpenTelemetry sink test tries to reach the CI collector. Locally the
connection fails in a controlled way and the test still passes.

### Coverage (Linux, lcov)

The `*-coverage-run` workflows build and run the tests, then write the report to
`build/<gcc|clang>-coverage/coverage/html/index.html`.

The Clang report shows a much lower branch percentage than GCC's, because the two compilers
count branches differently: compare reports from the same compiler only.

### Sanitizers (Linux, Clang)

The compiler adds checks to the program, and every test runs with them:

| Workflow | Finds |
|---|---|
| `clang-tsan-run` | Data races and possible deadlocks (ThreadSanitizer) |
| `clang-asan-run` | Use of freed memory, buffer overflows, leaks (AddressSanitizer) and undefined behavior (UndefinedBehaviorSanitizer) |

They are separate because the two kinds of check can't be combined in one program. They only
check the code that the tests run. To run one suite, call the program directly:

```bash
build/clang-tsan/bin/tests --lib=channels
```

## Benchmarks

The `*-benchmarks-run` workflows build and run every benchmark in Release. To choose what runs,
build and call the `benchmarks` program directly:

```bash
build/gcc/release/bin/benchmarks                             # every benchmark
build/gcc/release/bin/benchmarks --lib=channels,pipelines    # selected benchmarks
build/gcc/release/bin/benchmarks --list                      # names
```

The results are printed on the screen and saved to
`benchmarks/results/<gcc|clang|msvc>/<name>.md`, replacing the previous ones. Debug
builds only print them.

## Adding files

CMake picks up new `.cpp` files by itself. The Visual Studio projects list their
files explicitly, so add them there too (**Add > New Item**, or **Show All Files >
Include In Project**). The `visual_studio_projects` CTest test fails when the two
differ; run it alone with:

```bash
cmake -P cmake/CheckVisualStudioProjects.cmake
```

| To add | Create | Also update |
|---|---|---|
| A test suite | `tests/<suite>.cpp` | `tests.vcxproj` |
| A benchmark | `benchmarks/<name>.cpp` | `benchmarks.vcxproj`, the list in `benchmarks/main.cpp` |
| A sample | `samples/<name>/<name>.cpp` and `<name>.vcxproj` | `xtd.slnx` |
| A public header | `include/xtd/<name>.h`, `tests/header_check/<name>.cpp` | `xtd.vcxproj`, `tests.vcxproj`, `CMakeLists.txt` |

## Using xtd in another project

**CMake**

```cmake
add_subdirectory(path/to/xtd)          # or: find_package(xtd CONFIG REQUIRED)
target_link_libraries(my_app PRIVATE xtd::xtd)
```

For `find_package`, install first with
`cmake --install build/gcc/release/obj --prefix /opt/xtd` and set
`CMAKE_PREFIX_PATH=/opt/xtd`.

**Visual Studio**: import the property sheet in your `.vcxproj`. It sets the
include path, the language level, the required compiler flags and `ws2_32.lib`:

```xml
<ImportGroup Label="PropertySheets">
  <Import Project="path\to\xtd\msbuild\xtd.props" />
</ImportGroup>
```

**Command line**

```bash
g++ -std=c++23 -pthread -I<xtd>/include app.cpp -o app
```

```powershell
cl /std:c++latest /EHsc /utf-8 /Zc:preprocessor /Zc:__cplusplus /permissive- /I<xtd>\include app.cpp ws2_32.lib
```

## CMake options

| Option | Default | Meaning |
|---|---|---|
| `XTD_BUILD_TESTS` | ON | Build the tests |
| `XTD_BUILD_SAMPLES` | ON | Build the samples |
| `XTD_BUILD_BENCHMARKS` | ON | Build the benchmarks |
| `XTD_WARNINGS_AS_ERRORS` | ON | `-Werror` or `/WX` in the tests |
| `XTD_ENABLE_COVERAGE` | OFF | Instrument the tests (GCC/Clang) |
| `XTD_SANITIZER` | empty | `thread` or `address,undefined`: run the tests with those checks (GCC/Clang) |
| `XTD_OTEL_TRANSPORT` | AUTO | `AUTO`, `CURL` or `NATIVE`; AUTO uses libcurl when found |
| `XTD_OTEL_DEBUG_TRANSPORT` | OFF | Print OpenTelemetry requests and responses |
| `XTD_INSTALL` | ON | Generate install rules |

Tests, samples, benchmarks and install rules default to OFF when xtd is a
subdirectory of another project.

The Visual Studio solution always uses the native OpenTelemetry transport (http
only). For https on Windows, use CMake with libcurl from vcpkg.

## Troubleshooting

* **`fatal error: print: No such file or directory`** (Linux): GCC is older than
  14. Install `g++-14` and pass `-DCMAKE_CXX_COMPILER=g++-14`.
* **`No CMAKE_CXX_COMPILER could be found`** (Windows): use the x64
  Native Tools Command Prompt for VS, or open `xtd.slnx` instead.
* **`XTD_OTEL_TRANSPORT=CURL but libcurl was not found`**: install libcurl or use
  `-DXTD_OTEL_TRANSPORT=NATIVE`.
* **Odd emoji or colors in the Windows console**: prefer Windows Terminal, and
  call `xtd::platform::configure_console()` at the start of `main()`.
