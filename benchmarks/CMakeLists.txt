# -----------------------------------------------------------------------------
# Benchmarks (nanobench): one executable per benchmarks/*.cpp file: xtd_bench_<name>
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

set(XTD_BENCHMARK_TARGETS "")
set(run_all_commands "")

foreach(source IN LISTS XTD_BENCHMARK_SOURCES)
    get_filename_component(name "${source}" NAME_WE)
    set(target "xtd_bench_${name}")

    xtd_collect_local_headers(bench_headers "${source}")
    add_executable(${target} "${source}" ${bench_headers})
    source_group(TREE "${CMAKE_CURRENT_SOURCE_DIR}" FILES "${source}" ${bench_headers})
    target_include_directories(${target} PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")

    xtd_configure_executable(${target})

    set_target_properties(${target} PROPERTIES FOLDER "benchmarks")
    list(APPEND XTD_BENCHMARK_TARGETS ${target})

    set(run_commands
        COMMAND ${CMAKE_COMMAND} -E echo "Running ${target}"
        COMMAND ${CMAKE_COMMAND}
            -DEXECUTABLE=$<TARGET_FILE:${target}>
            -DOUTPUT=${XTD_BENCHMARK_RESULTS_DIR}/${name}.md
            -P "${PROJECT_SOURCE_DIR}/cmake/RunAndTee.cmake"
    )
    list(APPEND run_all_commands ${run_commands})

    # run_benchmark_<name>: runs only this benchmark and stores its output.
    add_custom_target(run_benchmark_${name}
        ${run_commands}
        DEPENDS ${target}
        WORKING_DIRECTORY "${PROJECT_BINARY_DIR}"
        USES_TERMINAL
        VERBATIM
    )
    set_target_properties(run_benchmark_${name} PROPERTIES FOLDER "benchmarks/run")
endforeach()

# run_benchmarks: every benchmark, strictly one after the other inside a single
# target (parallel runs would distort the measurements).
add_custom_target(run_benchmarks
    ${run_all_commands}
    COMMAND ${CMAKE_COMMAND} -E echo "Benchmark results: ${XTD_BENCHMARK_RESULTS_DIR}"
    DEPENDS ${XTD_BENCHMARK_TARGETS}
    WORKING_DIRECTORY "${PROJECT_BINARY_DIR}"
    USES_TERMINAL
    VERBATIM
)
set_target_properties(run_benchmarks PROPERTIES FOLDER "benchmarks")
