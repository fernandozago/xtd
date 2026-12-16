# -----------------------------------------------------------------------------
# Samples: one executable per samples/<name>/<name>.cpp.
# -----------------------------------------------------------------------------
file(GLOB XTD_SAMPLE_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/*/*.cpp")

foreach(source IN LISTS XTD_SAMPLE_SOURCES)
    get_filename_component(name "${source}" NAME_WE)
    get_filename_component(sample_dir "${source}" DIRECTORY)
    get_filename_component(dir_name "${sample_dir}" NAME)
    if(NOT name STREQUAL dir_name)
        message(FATAL_ERROR "Sample source '${source}' must match its directory name")
    endif()

    add_executable(${name} "${source}")
    xtd_configure_executable(${name})
endforeach()
