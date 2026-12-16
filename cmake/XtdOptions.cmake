# -----------------------------------------------------------------------------
# User-facing build options
# -----------------------------------------------------------------------------
include_guard(GLOBAL)

option(XTD_BUILD_TESTS          "Build the unit tests (Catch2)"                 ${PROJECT_IS_TOP_LEVEL})
option(XTD_BUILD_SAMPLES        "Build the sample applications"                 ${PROJECT_IS_TOP_LEVEL})
option(XTD_BUILD_BENCHMARKS     "Build the benchmarks (nanobench)"              ${PROJECT_IS_TOP_LEVEL})
option(XTD_WARNINGS_AS_ERRORS   "Treat compiler warnings as errors"             ON)
option(XTD_ENABLE_COVERAGE      "Instrument tests for code coverage (GCC/Clang)" OFF)
set(XTD_SANITIZER "" CACHE STRING "Runtime checks: 'thread' or 'address,undefined' (GCC/Clang); empty for none")
option(XTD_OTEL_DEBUG_TRANSPORT "Print OTEL requests/responses to stdout"       OFF)
option(XTD_INSTALL              "Generate install rules"                        ${PROJECT_IS_TOP_LEVEL})

set(XTD_OTEL_TRANSPORT "AUTO" CACHE STRING
    "HTTP transport used by xtd::otel_sink: AUTO (libcurl if available, else native sockets), CURL or NATIVE")
set_property(CACHE XTD_OTEL_TRANSPORT PROPERTY STRINGS AUTO CURL NATIVE)
