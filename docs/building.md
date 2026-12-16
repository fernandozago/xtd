# Building xtd

xtd is header-only: to *use* it there is nothing to build (see
[Using xtd in another project](#using-xtd-in-another-project)). This page covers
building the tests, samples and benchmarks.

| Platform | Open / build with | Output |
|---|---|---|
| Windows | `xtd.slnx` (Visual Studio) | `build\windows\` |
| Linux | CMake presets + GNU Make | `build/linux-<compiler>/` |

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
scripts/             Build, test and benchmark scripts
msbuild/             Property sheets shared by the Visual Studio projects
cmake/               CMake modules
docs/                This guide and the API references
docker_compose/      Local observability stacks
```

Each `.vcxproj` sits next to the sources it builds.

Dependencies between headers: `channels.h`, `concurrent_cache.h` and
`pipelines.h` need only the standard library. `logging.h` includes `channels.h`
and `platform.h`, plus libcurl when `XTD_OTEL_TRANSPORT_CURL` is defined.

## Windows (Visual Studio)

Requirements: Visual Studio 2026 with the **Desktop development with C++**
workload. Visual Studio 2022 17.14 or newer should also work; the projects use
whichever toolset the installed version provides.

1. Open `xtd.slnx`.
2. Choose Debug or Release and build (Ctrl+Shift+B).
3. Right-click `tests`, `benchmarks` or a sample > **Set as Startup Project** > F5.

From any PowerShell terminal:

```powershell
.\scripts\build.ps1                    # whole solution, Debug
.\scripts\build.ps1 --release          # whole solution, Release
.\scripts\build.ps1 chat --release     # one project
.\build\windows\bin\Release\chat.exe
```

If Windows blocks the scripts, allow local ones once:
`Set-ExecutionPolicy -Scope CurrentUser RemoteSigned`.

## Linux (GCC or Clang)

Requirements: CMake 3.25+, GNU Make and GCC 14+ or Clang 18+ (with libstdc++ 14+).
libcurl is optional.

```bash
cmake --preset linux-gcc-release            # first time only: create the build folder
cmake --build --preset linux-gcc-release    # build everything
build/linux-gcc/bin/Release/tests           # run any program
build/linux-gcc/bin/Release/chat 9090
```

Presets: `linux-gcc-debug`, `linux-gcc-release`, `linux-clang-debug`,
`linux-clang-release`, `linux-gcc-coverage`.

Both platforms use the same output folders:

| | Windows | Linux |
|---|---|---|
| Programs | `build\windows\bin\<Debug\|Release>\` | `build/linux-<compiler>/bin/<Debug\|Release>/` |
| Intermediate files | `build\windows\obj\` | `build/linux-<compiler>/obj/<Debug\|Release>/` |
| JUnit reports | `build\windows\test-results\` | `build/linux-<compiler>/test-results/` |

The coverage preset keeps everything in `build/linux-gcc-coverage/`.

To change an option or use a specific compiler version, pass it when creating the build
folder. Changing the compiler needs a fresh folder:

```bash
cmake --preset linux-gcc-release -DCMAKE_CXX_COMPILER=g++-14
cmake --build --preset linux-gcc-release
```

## Tests

```bash
./scripts/run_tests.sh                             # every suite, Debug
./scripts/run_tests.sh --lib=channels,pipelines    # selected suites
./scripts/run_tests.sh --release                   # Release
```

On Windows use `.\scripts\run_tests.ps1` with the same options. The suites are
`channels`, `concurrent_cache`, `logging` and `pipelines`. JUnit reports go to
`build/linux-<compiler>/test-results/` or `build\windows\test-results\`.

The executable can also be run directly, with any Catch2 option:
`tests --lib=pipelines --durations yes`.

The OpenTelemetry sink test tries to reach the CI collector. Locally the
connection fails in a controlled way and the test still passes.

### Coverage (Linux, GCC, lcov)

```bash
cmake --workflow --preset linux-gcc-coverage
```

This single command configures, builds, runs the tests and writes the report.

The report is written to `build/linux-gcc-coverage/coverage/html/index.html`.

## Benchmarks

```bash
./scripts/run_benchmarks.sh                             # every benchmark
./scripts/run_benchmarks.sh --lib=channels,pipelines    # selected benchmarks
```

On Windows use `.\scripts\run_benchmarks.ps1`. The benchmarks are `channels`,
`concurrent_cache`, `memory_pools` and `pipelines`. Results are written to
`benchmarks/results/<linux|windows>/<name>.md`; the scripts never commit or push.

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
`cmake --install build/linux-gcc/obj/Release --prefix /opt/xtd` and set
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
| `XTD_OTEL_TRANSPORT` | AUTO | `AUTO`, `CURL` or `NATIVE`; AUTO uses libcurl when found |
| `XTD_OTEL_DEBUG_TRANSPORT` | OFF | Print OpenTelemetry requests and responses |
| `XTD_INSTALL` | ON | Generate install rules |

Tests, samples, benchmarks and install rules default to OFF when xtd is a
subdirectory of another project.

The Visual Studio solution always uses the native OpenTelemetry transport (http
only). For https on Windows, use CMake with libcurl from vcpkg.

## CMake on Windows

Not needed for development, but supported for consumers and for clangd. Open the
**x64 Native Tools Command Prompt for VS**, which puts CMake, Ninja and the 64-bit
`cl.exe` on the PATH. Configuring also writes the `compile_commands.json` clangd uses:

```bat
cmake --preset windows-msvc-debug
cmake --build --preset windows-msvc-debug
build\windows-msvc-debug\bin\tests.exe
```

## Troubleshooting

* **`fatal error: print: No such file or directory`** (Linux): GCC is older than
  14. Install `g++-14` and pass `-DCMAKE_CXX_COMPILER=g++-14`.
* **`No CMAKE_CXX_COMPILER could be found`** (Windows): use the x64
  Native Tools Command Prompt for VS, or open `xtd.slnx` instead.
* **`XTD_OTEL_TRANSPORT=CURL but libcurl was not found`**: install libcurl or use
  `-DXTD_OTEL_TRANSPORT=NATIVE`.
* **Odd emoji or colors in the Windows console**: prefer Windows Terminal, and
  call `xtd::platform::configure_console()` at the start of `main()`.
