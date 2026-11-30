# Runs one benchmark, prints its combined output and stores it in OUTPUT.
# Usage: cmake -DEXECUTABLE=<path> -DBENCHMARK=<name> -DOUTPUT=<file> -P RunAndTee.cmake

if(NOT EXECUTABLE OR NOT OUTPUT OR NOT BENCHMARK)
    message(FATAL_ERROR "RunAndTee.cmake requires EXECUTABLE, BENCHMARK and OUTPUT")
endif()

execute_process(
    COMMAND "${EXECUTABLE}" "--lib=${BENCHMARK}"
    OUTPUT_VARIABLE output
    ERROR_VARIABLE  output
    RESULT_VARIABLE result
)

get_filename_component(output_dir "${OUTPUT}" DIRECTORY)
file(MAKE_DIRECTORY "${output_dir}")
file(WRITE "${OUTPUT}" "${output}")
message("${output}")

if(NOT result EQUAL 0)
    message(FATAL_ERROR "${EXECUTABLE} failed with exit code ${result}")
endif()
