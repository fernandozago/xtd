# -----------------------------------------------------------------------------
# `coverage` target (GCC or Clang, with lcov/genhtml)
#
#   cmake --workflow gcc-coverage-run
#   cmake --workflow clang-coverage-run
#
# Builds and runs the whole test suite, captures gcov data and writes an HTML report for
# the library headers (include/xtd) to <build>/coverage/html/index.html.
# -----------------------------------------------------------------------------
include_guard(GLOBAL)

function(xtd_add_coverage_target)
    if(NOT XTD_ENABLE_COVERAGE)
        return()
    endif()

    if(NOT CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
        message(WARNING "The 'coverage' report target requires GCC or Clang; it is not created for ${CMAKE_CXX_COMPILER_ID}.")
        return()
    endif()

    find_program(XTD_LCOV lcov)
    find_program(XTD_GENHTML genhtml)

    # Use the tool that belongs to the active compiler (e.g. gcov-15 for g++-15): other
    # versions may not read its data. Clang's equivalent of gcov is "llvm-cov gcov".
    if(CMAKE_CXX_COMPILER_ID MATCHES "Clang")
        set(gcov_program llvm-cov)
        # It writes nothing for files without code of their own (tests/header_check).
        set(gcov_arguments --gcov-tool gcov --ignore-errors empty)
    else()
        set(gcov_program gcov)
        set(gcov_arguments)
    endif()
    execute_process(
        COMMAND "${CMAKE_CXX_COMPILER}" -print-prog-name=${gcov_program}
        OUTPUT_VARIABLE gcov_name
        OUTPUT_STRIP_TRAILING_WHITESPACE
        ERROR_QUIET
    )
    find_program(XTD_GCOV NAMES "${gcov_name}" ${gcov_program})

    if(NOT XTD_LCOV OR NOT XTD_GENHTML OR NOT XTD_GCOV)
        message(WARNING "lcov, genhtml or ${gcov_program} not found; the 'coverage' target is not available. "
                        "Install them (e.g. sudo apt install lcov, plus llvm for Clang).")
        return()
    endif()

    set(coverage_dir "${PROJECT_BINARY_DIR}/coverage")
    set(raw_info     "${coverage_dir}/coverage.raw.info")
    set(final_info   "${coverage_dir}/coverage.info")
    set(html_dir     "${coverage_dir}/html")

    # Options shared by every lcov/genhtml call (lcov 2.x).
    set(lcov_common
        --branch-coverage
        --rc no_exception_branch=1
        --ignore-errors inconsistent,mismatch,unused
    )

    add_custom_target(coverage
        COMMAND ${CMAKE_COMMAND} -E rm -rf "${coverage_dir}"
        COMMAND ${CMAKE_COMMAND} -E make_directory "${html_dir}"
        COMMAND "${XTD_LCOV}" --zerocounters --directory "${PROJECT_BINARY_DIR}" --quiet

        COMMAND "${CMAKE_CTEST_COMMAND}" --test-dir "${PROJECT_BINARY_DIR}" --output-on-failure

        COMMAND "${XTD_LCOV}" --capture
            --directory "${PROJECT_BINARY_DIR}"
            --base-directory "${PROJECT_SOURCE_DIR}"
            --no-external
            --gcov-tool "${XTD_GCOV}" ${gcov_arguments}
            ${lcov_common}
            --output-file "${raw_info}"

        # Report only the library itself: tests, samples and third-party code are excluded.
        COMMAND "${XTD_LCOV}" --extract "${raw_info}" "${PROJECT_SOURCE_DIR}/include/*"
            ${lcov_common}
            --output-file "${final_info}"

        COMMAND "${XTD_GENHTML}" "${final_info}"
            --function-coverage
            --demangle-cpp
            --legend
            --sort
            --dark-mode
            --title "XTD Test Coverage"
            --header-title "XTD Code Coverage"
            --output-directory "${html_dir}"
            ${lcov_common}

        COMMAND "${XTD_LCOV}" --summary "${final_info}" ${lcov_common}
        COMMAND ${CMAKE_COMMAND} -E echo "Coverage report: ${html_dir}/index.html"

        WORKING_DIRECTORY "${PROJECT_BINARY_DIR}"
        USES_TERMINAL
        VERBATIM
        COMMENT "Running tests and generating the coverage report"
    )
    add_dependencies(coverage tests)
endfunction()
