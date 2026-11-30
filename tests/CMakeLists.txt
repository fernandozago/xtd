# -----------------------------------------------------------------------------
# Unit tests (Catch2 v3 amalgamated)
# -----------------------------------------------------------------------------

add_library(xtd_catch2 STATIC third_party/catch2/catch_amalgamated.cpp)
target_include_directories(xtd_catch2 SYSTEM PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/third_party/catch2")
target_compile_features(xtd_catch2 PUBLIC cxx_std_23)
if(MSVC)
    target_compile_options(xtd_catch2 PRIVATE /bigobj /utf-8)
endif()

include(XtdSourceHeaders)

set(XTD_TEST_RESULTS_DIR "${PROJECT_BINARY_DIR}/test-results")
file(MAKE_DIRECTORY "${XTD_TEST_RESULTS_DIR}")

# One executable per top-level tests/*.cpp file: xtd_test_<name>
file(GLOB XTD_TEST_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/*.cpp")

foreach(source IN LISTS XTD_TEST_SOURCES)
    get_filename_component(name "${source}" NAME_WE)
    set(target "xtd_test_${name}")

    # Headers only #included by the .cpp are listed as sources so IDEs show them.
    xtd_collect_local_headers(test_headers "${source}" EXCLUDE "/third_party/catch2/")

    add_executable(${target} "${source}" ${test_headers})
    source_group(TREE "${CMAKE_CURRENT_SOURCE_DIR}" FILES "${source}" ${test_headers})
    target_include_directories(${target} PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
    target_link_libraries(${target} PRIVATE xtd_catch2)

    xtd_configure_executable(${target})
    xtd_enable_warnings(${target})
    xtd_enable_coverage(${target})

    set_target_properties(${target} PROPERTIES FOLDER "tests")

    add_test(
        NAME ${name}
        COMMAND ${target}
            --reporter console::out=-
            --reporter "junit::out=${XTD_TEST_RESULTS_DIR}/${name}.xml"
    )

    set_tests_properties(${name} PROPERTIES LABELS "unit")
endforeach()

if(WIN32)
    # Process memory statistics (GetProcessMemoryInfo) used by the pipeline memory tests.
    target_link_libraries(xtd_test_pipelines PRIVATE psapi)
endif()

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

add_library(xtd_header_check OBJECT ${header_check_sources})
xtd_configure_executable(xtd_header_check)
xtd_enable_warnings(xtd_header_check)
set_target_properties(xtd_header_check PROPERTIES FOLDER "tests")

# -----------------------------------------------------------------------------
# Coverage report (XTD_ENABLE_COVERAGE=ON, GCC): `--target coverage`
# -----------------------------------------------------------------------------
include(XtdCoverage)
xtd_add_coverage_target()
