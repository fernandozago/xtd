# -----------------------------------------------------------------------------
# Samples: one executable per samples/<name>/<name>.cpp.
# -----------------------------------------------------------------------------

include(XtdSourceHeaders)

file(GLOB XTD_SAMPLE_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/*/*.cpp")

foreach(source IN LISTS XTD_SAMPLE_SOURCES)
    get_filename_component(name "${source}" NAME_WE)
    get_filename_component(sample_dir "${source}" DIRECTORY)
    get_filename_component(dir_name "${sample_dir}" NAME)
    if(NOT name STREQUAL dir_name)
        message(FATAL_ERROR "Sample source '${source}' must match its directory name")
    endif()
    set(target "${name}")

    xtd_collect_local_headers(sample_headers "${source}")
    file(GLOB local_headers CONFIGURE_DEPENDS "${sample_dir}/*.h" "${sample_dir}/*.hpp")
    list(APPEND sample_headers ${local_headers})
    list(REMOVE_DUPLICATES sample_headers)
    add_executable(${target} "${source}" ${sample_headers})
    source_group("" FILES "${source}")
    source_group("Header Files" FILES ${sample_headers})
    target_include_directories(${target} PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")

    xtd_configure_executable(${target})

    set_target_properties(${target} PROPERTIES FOLDER "samples")
endforeach()
