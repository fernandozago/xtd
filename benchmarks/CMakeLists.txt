# -----------------------------------------------------------------------------
# Benchmarks (nanobench): one executable, benchmarks.
# Each benchmarks/<name>.cpp exposes int run_<name>_benchmark(), listed in main.cpp.
#
# scripts/run_benchmarks.sh and .ps1 build in Release and write one result file
# per benchmark. They never commit or push.
# -----------------------------------------------------------------------------
file(GLOB XTD_BENCHMARK_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/*.cpp")

add_executable(benchmarks ${XTD_BENCHMARK_SOURCES})
target_include_directories(benchmarks PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
target_include_directories(benchmarks SYSTEM PRIVATE "${PROJECT_SOURCE_DIR}/third_party/nanobench")
xtd_configure_executable(benchmarks)
