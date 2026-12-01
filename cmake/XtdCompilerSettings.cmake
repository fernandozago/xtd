# -----------------------------------------------------------------------------
# Compiler settings shared by every first-party target (tests, samples, benchmarks)
# -----------------------------------------------------------------------------
include_guard(GLOBAL)

# Strict warning set applied to tests and the header self-containment check.
function(xtd_enable_warnings target)
    if(MSVC)
        target_compile_options(${target} PRIVATE
            /W4
            /w14242   # conversion, possible loss of data
            /w14254   # larger bit field to smaller, possible loss of data
            /w14263   # member function does not override any base class virtual member function
            /w14265   # class has virtual functions, but destructor is not virtual
            /w14287   # unsigned/negative constant mismatch
            /w14296   # expression is always true/false
            /w14311   # pointer truncation
            /w14826   # conversion is sign-extended
            /w14905   # wide string literal cast to LPSTR
            /w14906   # string literal cast to LPWSTR
            /w14928   # illegal copy-initialization
        )

        if(XTD_WARNINGS_AS_ERRORS)
            target_compile_options(${target} PRIVATE /WX)
        endif()
    else()
        target_compile_options(${target} PRIVATE
            -Wall -Wextra -Wpedantic -pedantic-errors
            -Wconversion -Wsign-conversion -Wshadow
            -Wformat=2 -Wundef -Wcast-align -Wcast-qual
            -Wold-style-cast -Woverloaded-virtual
            -Wnon-virtual-dtor -Wnull-dereference
            -Wdouble-promotion -Wswitch-enum
        )

        if(CMAKE_CXX_COMPILER_ID MATCHES "Clang")
            target_compile_options(${target} PRIVATE
                -Wextra-semi
                -Wimplicit-fallthrough
                -Wnewline-eof
                -Wzero-as-null-pointer-constant
            )
        elseif(CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
            target_compile_options(${target} PRIVATE
                -Wduplicated-cond
                -Wduplicated-branches
                -Wlogical-op
                -Wuseless-cast
            )
        endif()

        if(XTD_WARNINGS_AS_ERRORS)
            target_compile_options(${target} PRIVATE -Werror)
        endif()
    endif()
endfunction()

# Coverage instrumentation (GCC: gcov, Clang: source-based coverage).
function(xtd_enable_coverage target)
    if(NOT XTD_ENABLE_COVERAGE)
        return()
    endif()

    if(CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
        # The tests update coverage counters from multiple threads.
        target_compile_options(${target} PRIVATE --coverage -fprofile-update=atomic -O0 -g)
        target_link_options(${target} PRIVATE --coverage)
    elseif(CMAKE_CXX_COMPILER_ID MATCHES "Clang" AND NOT MSVC)
        target_compile_options(${target} PRIVATE -fprofile-instr-generate -fcoverage-mapping -O0 -g)
        target_link_options(${target} PRIVATE -fprofile-instr-generate)
    else()
        message(WARNING "XTD_ENABLE_COVERAGE is not supported with ${CMAKE_CXX_COMPILER_ID}; ignoring.")
    endif()
endfunction()

# Common settings for every executable produced by this repository.
function(xtd_configure_executable target)
    target_link_libraries(${target} PRIVATE xtd::xtd)

    if(MSVC)
        # Large translation units (Catch2 + header-only library).
        target_compile_options(${target} PRIVATE /bigobj)
    endif()

    if(XTD_OTEL_DEBUG_TRANSPORT)
        target_compile_definitions(${target} PRIVATE OTEL_DEBUG_TRANSPORT)
    endif()
endfunction()

# Selects the HTTP transport used by xtd::otel_sink.
function(xtd_configure_otel_transport target)
    string(TOUPPER "${XTD_OTEL_TRANSPORT}" transport)

    if(transport STREQUAL "AUTO" OR transport STREQUAL "CURL")
        find_package(CURL QUIET)

        if(CURL_FOUND)
            set(transport "CURL")
        elseif(transport STREQUAL "CURL")
            message(FATAL_ERROR
                "XTD_OTEL_TRANSPORT=CURL but libcurl was not found. "
                "Install libcurl (Linux: libcurl4-openssl-dev / Windows: vcpkg install curl) "
                "or configure with -DXTD_OTEL_TRANSPORT=NATIVE.")
        else()
            set(transport "NATIVE")
        endif()
    endif()

    if(transport STREQUAL "CURL")
        target_link_libraries(${target} INTERFACE CURL::libcurl)
        target_compile_definitions(${target} INTERFACE XTD_OTEL_TRANSPORT_CURL)
    elseif(transport STREQUAL "NATIVE")
        target_compile_definitions(${target} INTERFACE XTD_OTEL_TRANSPORT_NATIVE)
    else()
        message(FATAL_ERROR "Invalid XTD_OTEL_TRANSPORT value: '${XTD_OTEL_TRANSPORT}' (expected AUTO, CURL or NATIVE)")
    endif()

    set(XTD_OTEL_TRANSPORT_RESOLVED "${transport}" CACHE INTERNAL "Resolved OTEL transport")
endfunction()

function(xtd_print_configuration_summary)
    if(NOT PROJECT_IS_TOP_LEVEL)
        return()
    endif()

    message(STATUS "")
    message(STATUS "xtd ${PROJECT_VERSION} configuration")
    message(STATUS "  Platform ............ ${CMAKE_SYSTEM_NAME} (${CMAKE_SYSTEM_PROCESSOR})")
    message(STATUS "  Compiler ............ ${CMAKE_CXX_COMPILER_ID} ${CMAKE_CXX_COMPILER_VERSION}")
    if(CMAKE_CONFIGURATION_TYPES)
        message(STATUS "  Configurations ...... ${CMAKE_CONFIGURATION_TYPES}")
    else()
        message(STATUS "  Build type .......... ${CMAKE_BUILD_TYPE}")
    endif()
    message(STATUS "  Tests ............... ${XTD_BUILD_TESTS}")
    message(STATUS "  Samples ............. ${XTD_BUILD_SAMPLES}")
    message(STATUS "  Benchmarks .......... ${XTD_BUILD_BENCHMARKS}")
    message(STATUS "  Warnings as errors .. ${XTD_WARNINGS_AS_ERRORS}")
    message(STATUS "  Coverage ............ ${XTD_ENABLE_COVERAGE}")
    message(STATUS "  OTEL transport ...... ${XTD_OTEL_TRANSPORT_RESOLVED}")
    message(STATUS "")
endfunction()
