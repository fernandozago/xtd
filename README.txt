===============================================================================
 xtd - Build guide (Windows / Visual Studio and Linux)
===============================================================================

 xtd is a header-only C++23 library (channels, pipelines, concurrent_cache and
 logging). The official build system is CMake, with ready-made presets in
 CMakePresets.json. The same project opens directly in Visual Studio,
 VS Code or CLion, or can be used from the command line.

 Contents
   1. Requirements
   2. Project layout
   3. Windows - Visual Studio 2022 / 2026
   4. Linux - GCC or Clang
   5. Running tests, samples and benchmarks
   6. Build options
   7. Using xtd in another project
   8. Code coverage (Linux, GCC)
   9. Troubleshooting


-------------------------------------------------------------------------------
 1. REQUIREMENTS
-------------------------------------------------------------------------------

 All systems
   - CMake 3.25 or newer
   - Linux: GNU Make (build-essential package)
   - Windows: nothing extra; Visual Studio ships with CMake and Ninja
   - A compiler with C++23 support, including <print>, <format> and std::jthread:
       * MSVC 19.40+          (Visual Studio 2022 17.10+ or Visual Studio 2026)
       * GCC 14+              (GCC 15 is used in CI)
       * Clang 18+            (with libstdc++ 14+ or libc++ 18+)

 Optional
   - libcurl: HTTP transport for xtd::otel_sink with https support.
     Without libcurl the native transport is used (sockets, http only). With
     CMake the choice is automatic (option XTD_OTEL_TRANSPORT); without CMake,
     define XTD_OTEL_TRANSPORT_CURL and link libcurl to use it.


-------------------------------------------------------------------------------
 2. PROJECT LAYOUT
-------------------------------------------------------------------------------

   include/xtd/         The library: one single header per component.
                        Add "include" to the include path.
     platform.h         Portability layer (POSIX / Win32): files, sockets,
                        time, process, console, threads.
     channels.h         channel<T>, channel_reader, channel_writer
     concurrent_cache.h concurrent_cache<K, V>
     pipelines.h        pipeline, pipe_reader/writer, segmented_byte_view,
                        data_segment_storage, pipe_utils (files and any byte source;
                        sockets via platform::socket_reader)
     logging.h          logger, LOG_* macros, console, file and
                        OpenTelemetry sinks (curl/native transports)
   docs/                API reference (channels, pipelines, concurrent_cache, logging)
   tests/               Unit tests (Catch2, bundled in the repository)
   samples/             Examples (channel, pipeline, stdin, TCP chat)
   benchmarks/          Benchmarks (nanobench, bundled)
   cmake/               Project CMake modules
   CMakeLists.txt       Main build
   CMakePresets.json    Ready-made configurations for each platform/compiler
   generate-vs2026.ps1  Generates the Visual Studio 2026 solution (Windows)
   generate-msvc-debug.ps1  Configures MSVC Debug and the clangd database
   docker_compose\grafana.ps1  Starts the Grafana LGTM container using wslc
   run_tests.sh         Builds and runs the unit tests (Linux)
   run_tests.ps1        Builds and runs the unit tests (Windows)
   run_benchmarks.sh    Runs the benchmarks (Linux)
   run_benchmarks.ps1   Runs the benchmarks (Windows)

 Dependencies between headers:
   channels.h, concurrent_cache.h,
   pipelines.h                    -> standard library only
   logging.h                      -> channels.h, platform.h
                                     (+ libcurl, only with XTD_OTEL_TRANSPORT_CURL)

 Usage:
   #include <xtd/channels.h>
   #include <xtd/logging.h>       // logger + every sink, including otel_sink

 Visual Studio solution:
   xtd                  library project (the 5 headers + documentation;
                        header-only: nothing is compiled, no .lib is produced)
   tests                test suites and header self-containment check -> use xtd
   benchmarks           benchmark suites                             -> use xtd
   samples/             channels, chat, pipelines, stdin             -> use xtd
   CMakePredefinedTargets/  CMake utility targets

 All binaries are written to:  build/<preset>/bin/
   tests                tests           (--lib=<suite> selects suites)
   <name>               samples         (e.g. chat)
   benchmarks           benchmarks      (--lib=<name> selects benchmarks)


-------------------------------------------------------------------------------
 3. WINDOWS - VISUAL STUDIO 2022 / 2026
-------------------------------------------------------------------------------

 3.1 Installation
   In the "Visual Studio Installer", select the workload:
     "Desktop development with C++"
   and make sure these components are selected (they are by default):
     - MSVC v143 (2022) or v145 (2026) - x64/x86 build tools
     - C++ CMake tools for Windows
     - Windows 10/11 SDK

 Pick ONE of the three options below.

 3.2 Option A - Open the folder (recommended)
   1. Visual Studio > File > Open > Folder... > select the "xtd" folder.
   2. Visual Studio reads CMakePresets.json automatically.
      In the toolbar, pick the configure preset:
        "Windows x64 - MSVC - Debug"   or   "Windows x64 - MSVC - Release"
   3. Build > Build All  (Ctrl+Shift+B)
   4. Tests: Test > Test Explorer > Run All.
      (Tests are registered through CTest.)
   5. To run/debug a sample: select the startup item
      (e.g. "chat.exe") in the list next to the green button and press F5.

 3.3 Option B - Generate a solution (.slnx / .sln)

   Visual Studio 2026 - easiest way (no CMake installation needed):
     1. Close the solution in Visual Studio (if it is open).
     2. In the project root, right-click  generate-vs2026.ps1  and choose
        "Run with PowerShell", or run it from PowerShell:

            .\generate-vs2026.ps1

        The script finds Visual Studio 2026 and the CMake that ships with it,
        deletes  build\windows-vs2026  and generates the solution from scratch.
     3. Open the .slnx file whose full path the script prints at the end
        (build\windows-vs2026\xtd.slnx).

     If Windows blocks running scripts, allow local scripts once
     (no administrator rights needed):

            Set-ExecutionPolicy -Scope CurrentUser RemoteSigned

     The scripts work in Windows PowerShell 5.1 and PowerShell 7+.

     Run the script again whenever you add/remove .cpp files or change a
     CMakeLists.txt. The solution is a generated file: do not commit it or
     change settings through it.

   From the command line ("Developer PowerShell for VS", which puts the
   Visual Studio CMake on the PATH), in the project folder:

     Visual Studio 2026:
       cmake --preset windows-vs2026
       start build\windows-vs2026\xtd.slnx

     Visual Studio 2022:
       cmake --preset windows-vs2022
       start build\windows-vs2022\xtd.sln

   In the solution, the "xtd" library project sits at the root and the other
   projects are in the tests, samples and benchmarks folders (see section 2).
   To run a sample, right-click it > "Set as Startup Project" and press F5.
   Build as usual (Debug/Release). You can also build and test from the
   command line:

       cmake --build --preset windows-vs2026-release
       ctest --preset windows-vs2026-release

   (Replace "2026" with "2022" if that is your version.)

 3.4 Option C - Command line (Ninja + MSVC)
   To configure Debug and generate the clangd compilation database from a
   regular PowerShell terminal using Visual Studio 2026:

       .\generate-msvc-debug.ps1

   The script preserves existing build settings and generates
   build\windows-msvc-debug\compile_commands.json. It does not configure the
   calling terminal's compiler environment.

   Open the "Developer PowerShell for VS" (or "x64 Native Tools Command Prompt")
   in the project folder:

       cmake --preset windows-msvc-release
       cmake --build --preset windows-msvc-release
       ctest --preset windows-msvc-release

   For Debug, replace "release" with "debug" in all three commands.

   IMPORTANT: use the Developer PowerShell / Native Tools Prompt. In a regular
   terminal cl.exe is not on the PATH and CMake cannot find the compiler.

 3.5 libcurl on Windows (optional)
   By default Windows uses the native transport (Winsock), with no dependencies.
   To use libcurl (only needed for https endpoints), install it with vcpkg
   and pass the toolchain:

       vcpkg install curl:x64-windows
       cmake --preset windows-msvc-release -DXTD_OTEL_TRANSPORT=CURL ^
             -DCMAKE_TOOLCHAIN_FILE=<vcpkg>\scripts\buildsystems\vcpkg.cmake


-------------------------------------------------------------------------------
 4. LINUX - GCC OR CLANG
-------------------------------------------------------------------------------

 4.1 Installing dependencies

   Ubuntu 24.04+ / Debian 13+:
       sudo apt update
       sudo apt install -y build-essential g++-14 cmake libcurl4-openssl-dev
       # If the default g++ is older than 14, use g++-14 (see 4.3).

   Fedora 40+:
       sudo dnf install -y gcc-c++ make cmake libcurl-devel

   Arch Linux:
       sudo pacman -S --needed base-devel cmake curl

   Clang (optional):
       sudo apt install -y clang-18      # or your distribution's equivalent

   Check the versions:
       g++ --version        (14 or newer)
       cmake --version      (3.25 or newer)

 4.2 Build and test (GCC)
   The Linux presets use the "Unix Makefiles" generator (GNU Make).
   In the project folder:

       cmake --preset linux-gcc-release
       cmake --build --preset linux-gcc-release -j "$(nproc)"
       ctest --preset linux-gcc-release

   "-j" builds in parallel (with Make the default is one file at a time).
   You can also run make directly in the generated folder:

       make -C build/linux-gcc-release -j "$(nproc)"
       make -C build/linux-gcc-release chat      # a single project

   Available presets:
       linux-gcc-debug      linux-gcc-release
       linux-clang-debug    linux-clang-release
       linux-gcc-coverage   (tests instrumented for coverage)

   List them all with:  cmake --list-presets

 4.3 Using a specific compiler version
   The presets use "g++" and "clang++". For another version, override it:

       cmake --preset linux-gcc-release -DCMAKE_CXX_COMPILER=g++-14
       cmake --preset linux-clang-release -DCMAKE_CXX_COMPILER=clang++-18

   Note: when changing the compiler of an already configured preset, delete
   the build/<preset> folder first (CMake does not allow changing the cached
   compiler).

 4.4 Without presets
       cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
       cmake --build build -j "$(nproc)"
       ctest --test-dir build --output-on-failure

 4.5 Visual Studio on Windows building for Linux (optional)
   Visual Studio can also build this project on a remote Linux machine or in
   WSL: Open Folder, pick the connection (Tools > Options > Cross Platform)
   and select a "Linux - ..." preset. The Linux presets already contain the
   "vendor" settings this requires.


-------------------------------------------------------------------------------
 5. RUNNING TESTS, SAMPLES AND BENCHMARKS
-------------------------------------------------------------------------------

 Replace <preset> with the preset you used (e.g. windows-msvc-release,
 linux-gcc-release). On Windows the executables end with ".exe" and, with the
 solution presets (windows-vs2026/2022), they are in bin\Debug or bin\Release.

 5.1 Tests
   Easiest: the scripts in the project root. They build the tests (Debug by
   default, Release with --release) and run the selected suites with CTest:

     Linux:
       ./run_tests.sh                             all
       ./run_tests.sh --lib=channels              a single suite
       ./run_tests.sh --lib=channels,pipelines    several
       ./run_tests.sh --release                   Release build

     Windows (uses the Visual Studio 2026 CMake; no special prompt needed):
       .\run_tests.ps1
       .\run_tests.ps1 --lib=channels
       .\run_tests.ps1 --release                  Release build

   Available suites: channels, concurrent_cache, logging, pipelines.
   Without --lib, every suite runs. tests is a single executable that
   also compiles every header on its own (self-containment check).
   The scripts use the "linux-tests" and "windows-tests" presets (with
   --release: "linux-tests-release" and the Release configuration of
   "windows-tests"), in their own build/ folders, and exit with a non-zero
   code when a test fails.
   JUnit reports: build/linux-tests/test-results/ (build/linux-tests-release/
   with --release) or build\windows-tests\test-results\.

   Directly with CTest, for any configured preset:
       ctest --preset <preset>                      # all
       ctest --preset <preset> -R pipelines         # a single suite
       build/<preset>/bin/tests --lib=pipelines     # running it directly
       build/<preset>/bin/tests "[pipeline]" --durations yes

   JUnit reports are written to build/<preset>/test-results/*.xml.

   Note: the "otel sink test" test tries to send logs to the host
   "otel-lgtm" (the CI collector). Locally the connection fails in a
   controlled way and the test passes, but it takes a few seconds.

 5.2 Samples
       build/<preset>/bin/channels bounded
       build/<preset>/bin/pipelines
       build/<preset>/bin/stdin
       build/<preset>/bin/chat [port]        (default: 9090)

   Chat: connect with a "raw" TCP client:
       Linux:    nc localhost 9090
       Windows:  ncat localhost 9090   (Nmap)  or  PuTTY "Raw" mode,
                 or  telnet localhost 9090
   Press Enter in the server terminal to stop it.
   Details: samples/chat/chat.md

   To start the Grafana LGTM container on Windows using WSL containers:
       .\docker_compose\grafana.ps1
   Open http://localhost:3000. Press Ctrl+C or run `wslc stop otel-lgtm`
   to stop it. The script removes the container and any anonymous volumes on
   exit, permanently deleting its data. It does not use or remove the
   bind-mounted directory used by grafana.yaml.

 5.3 Benchmarks
   Use the scripts in the project root. They build in Release and run the
   selected benchmarks. The scripts never commit or push: review the
   results and commit them yourself.

     Linux:
       ./run_benchmarks.sh                            all
       ./run_benchmarks.sh --lib=channels             a single one
       ./run_benchmarks.sh --lib=channels,pipelines   several

     Windows (uses the Visual Studio 2026 CMake; no special prompt needed):
       .\run_benchmarks.ps1
       .\run_benchmarks.ps1 --lib=channels

   Available benchmarks: channels, concurrent_cache, memory_pools, pipelines.
   The executable also supports --list and --lib=channels,pipelines; without
   --lib it runs every benchmark. Direct runs print to the console only.

   Results are kept separately per operating system:
       benchmarks/results/linux/<name>.md
       benchmarks/results/windows/<name>.md

   The scripts use the "linux-benchmark" and "windows-benchmark" presets, in
   their own build/ folders, without interfering with your other builds.

   Command-line equivalent (prints to console, without saving a report):
       cmake --preset linux-benchmark
       cmake --build --preset linux-benchmark --target benchmarks
       build/linux-benchmark/bin/benchmarks --lib=channels


-------------------------------------------------------------------------------
 6. BUILD OPTIONS
-------------------------------------------------------------------------------

 Pass them with -D<OPTION>=<value> when configuring, for example:
     cmake --preset linux-gcc-release -DXTD_BUILD_BENCHMARKS=OFF

   XTD_BUILD_TESTS            ON    Build the tests
   XTD_BUILD_SAMPLES          ON    Build the samples
   XTD_BUILD_BENCHMARKS       ON    Build the benchmarks
   XTD_WARNINGS_AS_ERRORS     ON    Treat warnings as errors (/WX or -Werror)
   XTD_ENABLE_COVERAGE        OFF   Instrument the tests (GCC/Clang)
   XTD_OTEL_TRANSPORT         AUTO  AUTO | CURL | NATIVE
                                    AUTO = libcurl if found, otherwise NATIVE
   XTD_OTEL_DEBUG_TRANSPORT   OFF   Print OTEL requests/responses
   XTD_INSTALL                ON    Generate install rules

 Personal local settings can go in CMakeUserPresets.json (ignored by git).


-------------------------------------------------------------------------------
 7. USING XTD IN ANOTHER PROJECT
-------------------------------------------------------------------------------

 7.1 As a subdirectory (simplest)
       add_subdirectory(path/to/xtd)
       target_link_libraries(my_app PRIVATE xtd::xtd)

   The xtd::xtd target already sets up: C++23, the include path, threads,
   ws2_32 on Windows, libcurl (if used) and the required MSVC flags
   (/utf-8, /Zc:preprocessor, /Zc:__cplusplus, /permissive-).
   Tests/samples/benchmarks are not built when xtd is not the top-level
   project.

 7.2 Installing
       cmake --preset linux-gcc-release
       cmake --install build/linux-gcc-release --prefix /opt/xtd
   In your project:
       find_package(xtd CONFIG REQUIRED)        # with CMAKE_PREFIX_PATH=/opt/xtd
       target_link_libraries(my_app PRIVATE xtd::xtd)

 7.3 Without CMake
   Linux:
       g++ -std=c++23 -pthread -I<xtd>/include app.cpp -o app [-lcurl]
   Windows (Developer Prompt):
       cl /std:c++latest /EHsc /utf-8 /Zc:preprocessor /Zc:__cplusplus ^
          /permissive- /I<xtd>\include app.cpp ws2_32.lib

 7.4 Copying the headers
   Since the library is header-only, you can also just copy the include/xtd
   folder into your project. channels.h, concurrent_cache.h and pipelines.h
   work on their own; the others need the headers listed in section 2
   (Dependencies).


-------------------------------------------------------------------------------
 8. CODE COVERAGE (LINUX, GCC)
-------------------------------------------------------------------------------

 Requires lcov (Ubuntu/Debian: sudo apt install -y lcov). In the project folder:

       cmake --preset linux-gcc-coverage
       cmake --build --preset linux-gcc-coverage -j "$(nproc)"
       cmake --build --preset linux-gcc-coverage --target coverage

 The "coverage" target runs every test and writes the HTML report for the
 library (include/xtd) to:

       build/linux-gcc-coverage/coverage/html/index.html

 CI uses the same procedure.


-------------------------------------------------------------------------------
 9. TROUBLESHOOTING
-------------------------------------------------------------------------------

 "'cmake' is not recognized as an internal or external command..." (Windows)
   -> CMake ships with Visual Studio, but it is not on the PATH of a regular
      terminal. Use generate-vs2026.ps1, the "Developer PowerShell for VS" or
      option 3.2 (Open Folder).

 generate-vs2026.ps1: "... is in use"
   -> The solution is open in Visual Studio. Close it and run the script
      again (nothing is deleted while the folder is in use).

 "No CMAKE_CXX_COMPILER could be found" / "cl.exe not found" (Windows)
   -> Use the "Developer PowerShell for VS" or open the project with
      option 3.2/3.3.

 "Ninja not found" (Windows, windows-msvc-* presets)
   -> Use the Developer PowerShell (it puts the Visual Studio Ninja on the
      PATH), generate-vs2026.ps1 or the windows-vs2026 / vs2022 preset.
      Ninja is not used on Linux.

 "fatal error: print: No such file or directory" (Linux)
   -> Your GCC is older than 14. Install g++-14 and use
      -DCMAKE_CXX_COMPILER=g++-14 (section 4.3).

 "CMake 3.25 or higher is required"
   -> Update CMake: your distribution's package, "pip install cmake",
      "snap install cmake --classic" or the Kitware APT repository.

 "XTD_OTEL_TRANSPORT=CURL but libcurl was not found"
   -> Install libcurl (libcurl4-openssl-dev / libcurl-devel / vcpkg curl)
      or use -DXTD_OTEL_TRANSPORT=NATIVE.

 Odd emojis or colors in the Windows console
   -> The chat sample and the benchmarks call
      xtd::platform::configure_console() (UTF-8 + ANSI colors); do the same
      at the start of your main().
      Prefer Windows Terminal; the classic console may lack emoji fonts.

 Windows Firewall blocks the chat
   -> Allow chat.exe when Windows asks, or use local
      connections only (localhost).
