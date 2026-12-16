# -----------------------------------------------------------------------------
# Benchmarks (nanobench): one executable, benchmarks.
# Each benchmarks/<name>.cpp exposes int run_<name>_benchmark(), listed in main.cpp.
# -----------------------------------------------------------------------------
file(GLOB XTD_BENCHMARK_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/*.cpp")

add_executable(benchmarks ${XTD_BENCHMARK_SOURCES})
target_include_directories(benchmarks PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
target_include_directories(benchmarks SYSTEM PRIVATE "${PROJECT_SOURCE_DIR}/third_party/nanobench")
xtd_configure_executable(benchmarks)

# Runs every benchmark: used by `cmake --workflow <compiler>-benchmarks-run`. CMake workflows have
# no step to run a program, so it is a target.
add_custom_target(run_benchmarks
    COMMAND benchmarks
    WORKING_DIRECTORY "${PROJECT_SOURCE_DIR}"
    USES_TERMINAL
    VERBATIM
    COMMENT "Running the benchmarks"
)
