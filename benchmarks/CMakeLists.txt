# -----------------------------------------------------------------------------
# Benchmarks (nanobench): one executable, benchmarks.
# Each benchmarks/<name>.cpp must expose int run_<name>_benchmark().
#
# Run targets (results are written to benchmarks/results/<platform>/<name>.md):
#   run_benchmarks           every benchmark
#   run_benchmark_<name>     one benchmark, e.g. run_benchmark_channels
#
# Prefer the run_benchmarks.sh / run_benchmarks.ps1 scripts at the repository
# root: they build in Release and run the selected benchmarks (they never
# commit or push).
# -----------------------------------------------------------------------------

include(XtdSourceHeaders)

file(GLOB XTD_BENCHMARK_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/*.cpp")

# Results are kept per platform, so Windows and Linux runs never overwrite each other.
string(TOLOWER "${CMAKE_SYSTEM_NAME}" XTD_BENCHMARK_PLATFORM)
set(XTD_BENCHMARK_RESULTS_DIR "${CMAKE_CURRENT_SOURCE_DIR}/results/${XTD_BENCHMARK_PLATFORM}")

set(benchmark_headers "")
set(benchmark_declarations "")
set(benchmark_entries "")
foreach(source IN LISTS XTD_BENCHMARK_SOURCES)
    get_filename_component(name "${source}" NAME_WE)
    if(NOT name MATCHES "^[a-zA-Z_][a-zA-Z0-9_]*$")
        message(FATAL_ERROR "Benchmark filename '${name}' is not a valid C++ identifier")
    endif()
    string(APPEND benchmark_declarations "int run_${name}_benchmark();\n")
    string(APPEND benchmark_entries "    {\"${name}\", run_${name}_benchmark},\n")
    xtd_collect_local_headers(bench_headers "${source}")
    list(APPEND benchmark_headers ${bench_headers})
endforeach()
list(REMOVE_DUPLICATES benchmark_headers)

# Keep the executable's suite list in sync with the source files and run targets.
file(CONFIGURE OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/benchmark_suites.h"
    CONTENT "${benchmark_declarations}\nnamespace {\nconstexpr benchmark_suite suites[] = {\n${benchmark_entries}};\n}\n")

set(benchmark_main "${CMAKE_CURRENT_SOURCE_DIR}/runner/main.cpp")
add_executable(benchmarks ${XTD_BENCHMARK_SOURCES} ${benchmark_headers} "${benchmark_main}")
source_group(TREE "${CMAKE_CURRENT_SOURCE_DIR}" FILES ${XTD_BENCHMARK_SOURCES} ${benchmark_headers} "${benchmark_main}")
target_include_directories(benchmarks PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}" "${CMAKE_CURRENT_BINARY_DIR}")
target_compile_definitions(benchmarks PRIVATE XTD_ALLOW_EXPERIMENTAL)
xtd_configure_executable(benchmarks)
set_target_properties(benchmarks PROPERTIES FOLDER "")

set(run_all_commands "")
foreach(source IN LISTS XTD_BENCHMARK_SOURCES)
    get_filename_component(name "${source}" NAME_WE)
    set(run_commands
        COMMAND ${CMAKE_COMMAND} -E echo "Running benchmark ${name}"
        COMMAND ${CMAKE_COMMAND}
            -DEXECUTABLE=$<TARGET_FILE:benchmarks>
            -DBENCHMARK=${name}
            -DOUTPUT=${XTD_BENCHMARK_RESULTS_DIR}/${name}.md
            -P "${PROJECT_SOURCE_DIR}/cmake/RunAndTee.cmake"
    )
    list(APPEND run_all_commands ${run_commands})

    # run_benchmark_<name>: runs only this benchmark and stores its output.
    add_custom_target(run_benchmark_${name}
        ${run_commands}
        DEPENDS benchmarks
        WORKING_DIRECTORY "${PROJECT_BINARY_DIR}"
        USES_TERMINAL
        VERBATIM
    )
    set_target_properties(run_benchmark_${name} PROPERTIES FOLDER "CMakePredefinedTargets")
endforeach()

# run_benchmarks: every benchmark, strictly one after the other inside a single
# target (parallel runs would distort the measurements).
add_custom_target(run_benchmarks
    ${run_all_commands}
    COMMAND ${CMAKE_COMMAND} -E echo "Benchmark results: ${XTD_BENCHMARK_RESULTS_DIR}"
    DEPENDS benchmarks
    WORKING_DIRECTORY "${PROJECT_BINARY_DIR}"
    USES_TERMINAL
    VERBATIM
)
set_target_properties(run_benchmarks PROPERTIES FOLDER "CMakePredefinedTargets")
