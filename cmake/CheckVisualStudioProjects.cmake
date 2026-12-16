# Checks that the hand-written Visual Studio projects match the files on disk.
#
#   cmake -P cmake/CheckVisualStudioProjects.cmake
#
# - every project is in xtd.slnx;
# - every .cpp/.h of a project folder is in its .vcxproj, and vice versa;
# - every public header has a self-containment check;
# - every benchmark is listed in benchmarks/main.cpp.
cmake_minimum_required(VERSION 3.25)

get_filename_component(root "${CMAKE_CURRENT_LIST_DIR}/.." ABSOLUTE)
set(errors "")

file(READ "${root}/xtd.slnx" solution)
file(GLOB_RECURSE projects RELATIVE "${root}"
    "${root}/include/*.vcxproj" "${root}/tests/*.vcxproj"
    "${root}/samples/*.vcxproj" "${root}/benchmarks/*.vcxproj")

file(GLOB sample_dirs LIST_DIRECTORIES true RELATIVE "${root}" "${root}/samples/*")
foreach(dir IN LISTS sample_dirs)
    get_filename_component(name "${dir}" NAME)
    if(IS_DIRECTORY "${root}/${dir}" AND NOT "${dir}/${name}.vcxproj" IN_LIST projects)
        list(APPEND errors "${dir} has no ${name}.vcxproj")
    endif()
endforeach()

foreach(project IN LISTS projects)
    string(FIND "${solution}" "Path=\"${project}\"" position)
    if(position EQUAL -1)
        list(APPEND errors "${project} is missing from xtd.slnx")
    endif()

    get_filename_component(dir "${root}/${project}" DIRECTORY)
    file(GLOB_RECURSE on_disk RELATIVE "${dir}" "${dir}/*.cpp" "${dir}/*.h")

    file(STRINGS "${root}/${project}" lines REGEX "<Cl(Compile|Include) Include=")
    set(listed "")
    foreach(line IN LISTS lines)
        string(REGEX REPLACE ".*Include=\"([^\"]+)\".*" "\\1" file "${line}")
        string(REPLACE "\\" "/" file "${file}")
        list(APPEND listed "${file}")
        if(NOT EXISTS "${dir}/${file}")
            list(APPEND errors "${project} lists ${file}, which does not exist")
        endif()
    endforeach()

    foreach(file IN LISTS on_disk)
        if(NOT file IN_LIST listed)
            list(APPEND errors "${file} is missing from ${project}")
        endif()
    endforeach()
endforeach()

file(GLOB headers "${root}/include/xtd/*.h")
foreach(header IN LISTS headers)
    get_filename_component(name "${header}" NAME_WE)
    if(NOT EXISTS "${root}/tests/header_check/${name}.cpp")
        list(APPEND errors "include/xtd/${name}.h has no tests/header_check/${name}.cpp")
    endif()
endforeach()

file(READ "${root}/benchmarks/main.cpp" benchmark_main)
file(GLOB benchmarks "${root}/benchmarks/*.cpp")
foreach(benchmark IN LISTS benchmarks)
    get_filename_component(name "${benchmark}" NAME_WE)
    string(FIND "${benchmark_main}" "{ \"${name}\", run_${name}_benchmark }" position)
    if(NOT name STREQUAL "main" AND position EQUAL -1)
        list(APPEND errors "benchmark ${name} is missing from benchmarks/main.cpp")
    endif()
endforeach()

if(errors)
    list(JOIN errors "\n  " errors)
    message(FATAL_ERROR "The Visual Studio projects are out of date:\n  ${errors}")
endif()
list(LENGTH projects count)
message(STATUS "${count} Visual Studio projects match the files on disk")
