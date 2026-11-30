# -----------------------------------------------------------------------------
# Samples: one executable per top-level samples/*.cpp file: xtd_sample_<name>
# -----------------------------------------------------------------------------

file(GLOB XTD_SAMPLE_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/*.cpp")

# samples/test.cpp is a local scratch file (see .gitignore) and is never part of the build.
list(FILTER XTD_SAMPLE_SOURCES EXCLUDE REGEX "/test\\.cpp$")

foreach(source IN LISTS XTD_SAMPLE_SOURCES)
    get_filename_component(name "${source}" NAME_WE)
    set(target "xtd_sample_${name}")

    add_executable(${target} "${source}")
    target_include_directories(${target} PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")

    xtd_configure_executable(${target})

    set_target_properties(${target} PROPERTIES FOLDER "samples")
endforeach()
