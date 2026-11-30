# Runs EXECUTABLE, prints its combined output and stores it in OUTPUT.
# Usage: cmake -DEXECUTABLE=<path> -DOUTPUT=<file> -P RunAndTee.cmake

if(NOT EXECUTABLE OR NOT OUTPUT)
    message(FATAL_ERROR "RunAndTee.cmake requires -DEXECUTABLE=<path> and -DOUTPUT=<file>")
endif()

execute_process(
    COMMAND "${EXECUTABLE}"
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
