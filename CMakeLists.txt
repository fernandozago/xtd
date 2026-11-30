cmake_minimum_required(VERSION 3.25)

project(xtd
    VERSION 1.0.0
    DESCRIPTION "Header-only C++23 concurrency library"
    LANGUAGES CXX
)

list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/cmake")

include(XtdOptions)
include(XtdCompilerSettings)

# -----------------------------------------------------------------------------
# Global build layout
# -----------------------------------------------------------------------------
if(PROJECT_IS_TOP_LEVEL)
    set(CMAKE_CXX_EXTENSIONS OFF)
    set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

    # Organize IDE solutions: xtd at the root, then tests/, samples/, benchmarks/
    # and CMake's own utility targets under CMakePredefinedTargets/.
    set_property(GLOBAL PROPERTY USE_FOLDERS ON)

    # Only two configurations are supported: Debug and Release.
    get_property(xtd_is_multi_config GLOBAL PROPERTY GENERATOR_IS_MULTI_CONFIG)
    if(xtd_is_multi_config)
        # Visual Studio / Ninja Multi-Config: drop CMake's MinSizeRel and RelWithDebInfo.
        set(CMAKE_CONFIGURATION_TYPES "Debug;Release" CACHE STRING "Available build configurations" FORCE)
    else()
        if(NOT CMAKE_BUILD_TYPE)
            set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type: Debug or Release" FORCE)
        endif()
        set_property(CACHE CMAKE_BUILD_TYPE PROPERTY STRINGS Debug Release)
    endif()

    set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${PROJECT_BINARY_DIR}/bin")
    set(CMAKE_LIBRARY_OUTPUT_DIRECTORY "${PROJECT_BINARY_DIR}/lib")
    set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY "${PROJECT_BINARY_DIR}/lib")
endif()

# -----------------------------------------------------------------------------
# Library target (header-only)
# -----------------------------------------------------------------------------
find_package(Threads REQUIRED)

# One self-contained header per component; consumers write #include <xtd/channels.h>.
set(XTD_PUBLIC_HEADERS
    include/xtd/platform.h            # OS abstraction (Win32 / POSIX)
    include/xtd/channels.h
    include/xtd/concurrent_cache.h
    include/xtd/pipelines.h
    include/xtd/logging.h             # logger + console, file and OpenTelemetry sinks
)

set(XTD_DOCUMENTATION
    README.md
    README.txt
    docs/channels.md
    docs/concurrent_cache.md
    docs/logging.md
    docs/pipelines.md
)

add_library(xtd INTERFACE)
add_library(xtd::xtd ALIAS xtd)

# Public headers: usage requirements (include path) + install rules.
target_sources(xtd INTERFACE
    FILE_SET HEADERS
    BASE_DIRS "${PROJECT_SOURCE_DIR}/include"
    FILES ${XTD_PUBLIC_HEADERS}
)

# IDE-only sources: make "xtd" a browsable library project in Visual Studio
# (nothing is compiled, no .lib is produced).
target_sources(xtd PRIVATE ${XTD_PUBLIC_HEADERS} ${XTD_DOCUMENTATION})
source_group("Header Files" FILES ${XTD_PUBLIC_HEADERS})
source_group("Documentation" FILES ${XTD_DOCUMENTATION})

target_compile_features(xtd INTERFACE cxx_std_23)
target_link_libraries(xtd INTERFACE Threads::Threads)

if(WIN32)
    # Winsock is required by the logging OTEL transport and the pipeline socket utilities.
    target_link_libraries(xtd INTERFACE ws2_32)
endif()

if(MSVC)
    target_compile_options(xtd INTERFACE
        /utf-8              # Sources and literals are UTF-8 (emoji, box drawing, etc.)
        /Zc:preprocessor    # Standard-conforming preprocessor (__VA_OPT__)
        /Zc:__cplusplus     # Report the real language level in __cplusplus
        /permissive-        # Standards conformance mode
    )
endif()

xtd_configure_otel_transport(xtd)

# -----------------------------------------------------------------------------
# Sub-projects
# -----------------------------------------------------------------------------
if(XTD_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()

if(XTD_BUILD_SAMPLES)
    add_subdirectory(samples)
endif()

if(XTD_BUILD_BENCHMARKS)
    add_subdirectory(benchmarks)
endif()

# -----------------------------------------------------------------------------
# Install / package config (header-only)
# -----------------------------------------------------------------------------
if(XTD_INSTALL)
    include(GNUInstallDirs)
    include(CMakePackageConfigHelpers)

    # Installs include/xtd/*.h to <prefix>/include/xtd/ and exports the include path.
    install(TARGETS xtd
        EXPORT xtdTargets
        FILE_SET HEADERS DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}"
    )

    install(EXPORT xtdTargets
        NAMESPACE xtd::
        DESTINATION "${CMAKE_INSTALL_LIBDIR}/cmake/xtd"
    )

    configure_package_config_file(
        "${PROJECT_SOURCE_DIR}/cmake/xtdConfig.cmake.in"
        "${PROJECT_BINARY_DIR}/xtdConfig.cmake"
        INSTALL_DESTINATION "${CMAKE_INSTALL_LIBDIR}/cmake/xtd"
    )

    write_basic_package_version_file(
        "${PROJECT_BINARY_DIR}/xtdConfigVersion.cmake"
        COMPATIBILITY SameMajorVersion
        ARCH_INDEPENDENT
    )

    install(FILES
        "${PROJECT_BINARY_DIR}/xtdConfig.cmake"
        "${PROJECT_BINARY_DIR}/xtdConfigVersion.cmake"
        DESTINATION "${CMAKE_INSTALL_LIBDIR}/cmake/xtd"
    )
endif()

xtd_print_configuration_summary()
