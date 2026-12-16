# -----------------------------------------------------------------------------
# tests: one executable with every suite (tests/<suite>.cpp) plus the header
# self-containment check. `tests --lib=a,b` runs only the listed suites.
# -----------------------------------------------------------------------------
file(GLOB XTD_TEST_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/*.cpp")

# Every public header must compile on its own (tests/header_check/<header>.cpp),
# with the full warning set.
file(GLOB XTD_HEADER_CHECKS CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/header_check/*.cpp")

set(catch2_dir "${PROJECT_SOURCE_DIR}/third_party/catch2")
set(catch2_source "${catch2_dir}/catch_amalgamated.cpp")
set_property(SOURCE "${catch2_source}" APPEND PROPERTY COMPILE_DEFINITIONS CATCH_AMALGAMATED_CUSTOM_MAIN)
if(NOT MSVC)
    set_property(SOURCE "${catch2_source}" APPEND PROPERTY COMPILE_OPTIONS -w)
endif()

add_executable(tests ${XTD_TEST_SOURCES} ${XTD_HEADER_CHECKS} "${catch2_source}")
target_include_directories(tests PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
target_include_directories(tests SYSTEM PRIVATE "${catch2_dir}")
# Some tests use REQUIRE from several threads.
target_compile_definitions(tests PRIVATE CATCH_CONFIG_THREAD_SAFE_ASSERTIONS)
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

# One ctest entry per suite: `ctest -R <suite>`.
if(NOT XTD_TEST_RESULTS_DIR)
    set(XTD_TEST_RESULTS_DIR "${PROJECT_BINARY_DIR}/test-results")
endif()
file(MAKE_DIRECTORY "${XTD_TEST_RESULTS_DIR}")

foreach(source IN LISTS XTD_TEST_SOURCES)
    get_filename_component(name "${source}" NAME_WE)
    if(name STREQUAL "main")
        continue()
    endif()
    add_test(
        NAME ${name}
        COMMAND tests --lib=${name}
            --reporter console::out=-
            --reporter "junit::out=${XTD_TEST_RESULTS_DIR}/${name}.xml"
    )
    set_tests_properties(${name} PROPERTIES LABELS "unit")
endforeach()

# xtd.slnx and the .vcxproj files are written by hand, while CMake globs its
# sources: fail when a file was added to one side only.
add_test(
    NAME visual_studio_projects
    COMMAND "${CMAKE_COMMAND}" -P "${PROJECT_SOURCE_DIR}/cmake/CheckVisualStudioProjects.cmake"
)

# -----------------------------------------------------------------------------
# Coverage report (XTD_ENABLE_COVERAGE=ON, GCC or Clang): `--target coverage`
# -----------------------------------------------------------------------------
include(XtdCoverage)
xtd_add_coverage_target()
