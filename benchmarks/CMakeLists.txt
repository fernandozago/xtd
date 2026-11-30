# -----------------------------------------------------------------------------
# Benchmarks (nanobench): one executable per benchmarks/*.cpp file: xtd_bench_<name>
# -----------------------------------------------------------------------------

file(GLOB XTD_BENCHMARK_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/*.cpp")

set(XTD_BENCHMARK_RESULTS_DIR "${CMAKE_CURRENT_SOURCE_DIR}/results")
set(XTD_BENCHMARK_TARGETS "")

foreach(source IN LISTS XTD_BENCHMARK_SOURCES)
    get_filename_component(name "${source}" NAME_WE)
    set(target "xtd_bench_${name}")

    add_executable(${target} "${source}")
    target_include_directories(${target} PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")

    xtd_configure_executable(${target})

    set_target_properties(${target} PROPERTIES FOLDER "benchmarks")
    list(APPEND XTD_BENCHMARK_TARGETS ${target})
endforeach()

# `cmake --build <dir> --target run_benchmarks` runs every benchmark and refreshes benchmarks/results/*.md
set(commands "")
foreach(target IN LISTS XTD_BENCHMARK_TARGETS)
    string(REPLACE "xtd_bench_" "" name "${target}")
    list(APPEND commands
        COMMAND ${CMAKE_COMMAND} -E echo "Running ${target}"
        COMMAND ${CMAKE_COMMAND}
            -DEXECUTABLE=$<TARGET_FILE:${target}>
            -DOUTPUT=${XTD_BENCHMARK_RESULTS_DIR}/${name}.md
            -P "${PROJECT_SOURCE_DIR}/cmake/RunAndTee.cmake"
    )
endforeach()

add_custom_target(run_benchmarks
    ${commands}
    DEPENDS ${XTD_BENCHMARK_TARGETS}
    WORKING_DIRECTORY "${PROJECT_BINARY_DIR}"
    USES_TERMINAL
    VERBATIM
)
set_target_properties(run_benchmarks PROPERTIES FOLDER "benchmarks")
