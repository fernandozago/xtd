# -----------------------------------------------------------------------------
# Samples: one executable per top-level samples/*.cpp file: xtd_sample_<name>
# -----------------------------------------------------------------------------

include(XtdSourceHeaders)

file(GLOB XTD_SAMPLE_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/*.cpp")

foreach(source IN LISTS XTD_SAMPLE_SOURCES)
    get_filename_component(name "${source}" NAME_WE)
    set(target "xtd_sample_${name}")

    xtd_collect_local_headers(sample_headers "${source}")
    add_executable(${target} "${source}" ${sample_headers})
    source_group(TREE "${CMAKE_CURRENT_SOURCE_DIR}" FILES "${source}" ${sample_headers})
    target_include_directories(${target} PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")

    xtd_configure_executable(${target})

    set_target_properties(${target} PROPERTIES FOLDER "samples")
endforeach()
