# -----------------------------------------------------------------------------
# Unit tests (Catch2 v3 amalgamated)
# -----------------------------------------------------------------------------

# Compile the bundled Catch2 implementation directly into tests.
set(catch2_source "${CMAKE_CURRENT_SOURCE_DIR}/third_party/catch2/catch_amalgamated.cpp")
set_property(SOURCE "${catch2_source}" APPEND PROPERTY COMPILE_DEFINITIONS CATCH_AMALGAMATED_CUSTOM_MAIN)
if(NOT MSVC)
    set_property(SOURCE "${catch2_source}" APPEND PROPERTY COMPILE_OPTIONS -w)
endif()

include(XtdSourceHeaders)

set(XTD_TEST_RESULTS_DIR "${PROJECT_BINARY_DIR}/test-results")
file(MAKE_DIRECTORY "${XTD_TEST_RESULTS_DIR}")

# -----------------------------------------------------------------------------
# Self-containment check: every public header must compile on its own, as the
# first and only include of a translation unit, with the full warning set.
# -----------------------------------------------------------------------------
set(header_check_sources "")
foreach(header IN LISTS XTD_PUBLIC_HEADERS)
    get_filename_component(header_name "${header}" NAME_WE)
    set(check_source "${CMAKE_CURRENT_BINARY_DIR}/header_check/${header_name}.cpp")
    file(CONFIGURE OUTPUT "${check_source}"
        CONTENT "#include <xtd/${header_name}.h>\n#include <xtd/${header_name}.h> // include guard check\n")
    list(APPEND header_check_sources "${check_source}")
endforeach()

# -----------------------------------------------------------------------------
# tests: one executable with every suite (tests/<suite>.cpp) plus the header
# self-containment check. `tests --lib=a,b` runs only the listed suites.
# -----------------------------------------------------------------------------
file(GLOB XTD_TEST_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/*.cpp")
list(REMOVE_ITEM XTD_TEST_SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/main.cpp")

set(XTD_TEST_SUITES "")
set(test_sources "${CMAKE_CURRENT_SOURCE_DIR}/main.cpp")
set(test_headers "")
foreach(source IN LISTS XTD_TEST_SOURCES)
    get_filename_component(name "${source}" NAME_WE)
    list(APPEND XTD_TEST_SUITES "${name}")
    list(APPEND test_sources "${source}")
    # Headers only #included by the .cpp are listed as sources so IDEs show them.
    xtd_collect_local_headers(suite_headers "${source}" EXCLUDE "/third_party/catch2/")
    list(APPEND test_headers ${suite_headers})
endforeach()
list(REMOVE_DUPLICATES test_headers)

add_executable(tests ${test_sources} ${test_headers} ${header_check_sources} "${catch2_source}")
source_group(TREE "${CMAKE_CURRENT_SOURCE_DIR}" FILES ${test_sources} ${test_headers})
source_group("header_check" FILES ${header_check_sources})
source_group("third_party\\catch2" FILES "${catch2_source}")
target_include_directories(tests PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
target_include_directories(tests SYSTEM PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/third_party/catch2")
if(WIN32)
    # Process memory statistics (GetProcessMemoryInfo) used by the pipeline memory tests.
    target_link_libraries(tests PRIVATE psapi)
endif()
if(DEFINED XTD_TEST_OTEL_ENDPOINT)
    target_compile_definitions(tests PRIVATE XTD_TEST_OTEL_ENDPOINT="${XTD_TEST_OTEL_ENDPOINT}")
endif()

xtd_configure_executable(tests)
xtd_enable_warnings(tests)
xtd_enable_coverage(tests)
set_target_properties(tests PROPERTIES FOLDER "")

# One ctest entry per suite: `ctest -R <suite>`.
foreach(name IN LISTS XTD_TEST_SUITES)
    add_test(
        NAME ${name}
        COMMAND tests --lib=${name}
            --reporter console::out=-
            --reporter "junit::out=${XTD_TEST_RESULTS_DIR}/${name}.xml"
    )
    set_tests_properties(${name} PROPERTIES LABELS "unit")
endforeach()

# -----------------------------------------------------------------------------
# Coverage report (XTD_ENABLE_COVERAGE=ON, GCC): `--target coverage`
# -----------------------------------------------------------------------------
include(XtdCoverage)
xtd_add_coverage_target()
