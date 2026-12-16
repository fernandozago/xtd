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

# Coverage instrumentation, in gcov format for both GCC and Clang.
function(xtd_enable_coverage target)
    if(NOT XTD_ENABLE_COVERAGE)
        return()
    endif()

    if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
        # The tests update coverage counters from multiple threads.
        target_compile_options(${target} PRIVATE --coverage -fprofile-update=atomic -O0 -g)
        target_link_options(${target} PRIVATE --coverage)
    else()
        message(WARNING "XTD_ENABLE_COVERAGE is not supported with ${CMAKE_CXX_COMPILER_ID}; ignoring.")
    endif()
endfunction()

# Runtime checks: data races (thread), or memory errors and undefined behavior
# (address,undefined). The two can't be combined in one program.
function(xtd_enable_sanitizer target)
    if(NOT XTD_SANITIZER)
        return()
    endif()

    if(NOT CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang" OR MSVC)
        message(FATAL_ERROR "XTD_SANITIZER requires GCC or Clang.")
    endif()

    # -O1 keeps the tests reasonably fast; undefined behavior stops the program instead of only printing.
    target_compile_options(${target} PRIVATE
        -fsanitize=${XTD_SANITIZER} -fno-sanitize-recover=all -fno-omit-frame-pointer -O1 -g)
    target_link_options(${target} PRIVATE -fsanitize=${XTD_SANITIZER})
    target_compile_definitions(${target} PRIVATE XTD_SANITIZER_ENABLED)
endfunction()

# Keeps a copy of the latest build's compile_commands.json in build/, where clangd finds it by
# itself: editors follow the last compiler used. Coverage and sanitizer builds are left out
# because they don't include the samples and benchmarks.
function(xtd_share_compile_commands)
    if(XTD_ENABLE_COVERAGE OR XTD_SANITIZER OR NOT CMAKE_GENERATOR MATCHES "Makefiles|Ninja")
        return()
    endif()

    # Copied while building: CMake only writes the file after this script has finished.
    add_custom_target(compile_commands
        COMMAND ${CMAKE_COMMAND} -E make_directory "${PROJECT_SOURCE_DIR}/build"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${PROJECT_BINARY_DIR}/compile_commands.json"
            "${PROJECT_SOURCE_DIR}/build/compile_commands.json"
        VERBATIM
        COMMENT "Updating build/compile_commands.json"
    )

    # cl.exe gets the standard library folders from the Visual Studio prompt. Write them to the
    # compile commands too, because clangd runs outside that prompt and may not find them.
    if(MSVC)
        file(TO_CMAKE_PATH "$ENV{INCLUDE}" system_includes)
        set(CMAKE_CXX_STANDARD_INCLUDE_DIRECTORIES "${system_includes}" PARENT_SCOPE)
    endif()
endfunction()

# Common settings for every executable produced by this repository.
function(xtd_configure_executable target)
    target_link_libraries(${target} PRIVATE xtd::xtd)

    xtd_enable_sanitizer(${target})

    if(TARGET compile_commands)
        add_dependencies(${target} compile_commands)
    endif()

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
    if(XTD_SANITIZER)
        message(STATUS "  Sanitizer ........... ${XTD_SANITIZER}")
    endif()
    message(STATUS "  OTEL transport ...... ${XTD_OTEL_TRANSPORT_RESOLVED}")
    message(STATUS "")
endfunction()
