cmake_minimum_required(VERSION 3.21)
project(QuirewiseGeometry VERSION 0.1.0 LANGUAGES C)

# Quirewise Geometry: dependency-free C11 planar geometry, affine matrices,
# Bezier evaluation and page/display/device mapping.  It deliberately has no
# dependency on any other Quirewise package or codec.

include(GNUInstallDirs)
include(CMakePackageConfigHelpers)
include(CTest)

option(QUIREWISE_GEOMETRY_BUILD_SHARED "Build quirewise_geometry as a shared library" OFF)
option(QUIREWISE_GEOMETRY_WARNINGS_AS_ERRORS "Treat compiler warnings as errors" OFF)
option(QUIREWISE_GEOMETRY_BUILD_EXAMPLES "Build example programs" OFF)

if(QUIREWISE_GEOMETRY_BUILD_SHARED)
    set(QWG_LIBRARY_TYPE SHARED)
else()
    set(QWG_LIBRARY_TYPE STATIC)
endif()

add_library(quirewise_geometry ${QWG_LIBRARY_TYPE} src/geometry.c)
add_library(Quirewise::Geometry ALIAS quirewise_geometry)
set_target_properties(quirewise_geometry PROPERTIES
    EXPORT_NAME Geometry
    OUTPUT_NAME quirewise_geometry
    POSITION_INDEPENDENT_CODE ON
    C_STANDARD 11
    C_STANDARD_REQUIRED ON
    C_EXTENSIONS OFF)
target_compile_features(quirewise_geometry PUBLIC c_std_11)
target_include_directories(quirewise_geometry
    PUBLIC
        "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>"
        "$<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>")

if(QUIREWISE_GEOMETRY_BUILD_SHARED)
    target_compile_definitions(quirewise_geometry
        PRIVATE QUIREWISE_GEOMETRY_EXPORTS
        PUBLIC QUIREWISE_GEOMETRY_SHARED)
    if(NOT WIN32)
        set_target_properties(quirewise_geometry PROPERTIES
            C_VISIBILITY_PRESET hidden
            VISIBILITY_INLINES_HIDDEN ON)
    endif()
endif()

if(NOT WIN32 AND NOT MSVC)
    # Static archives do not link libm for consumers on ELF platforms.
    target_link_libraries(quirewise_geometry INTERFACE m)
endif()

function(qwg_apply_warnings target)
    if(MSVC)
        target_compile_options(${target} PRIVATE /W4)
        if(QUIREWISE_GEOMETRY_WARNINGS_AS_ERRORS)
            target_compile_options(${target} PRIVATE /WX)
        endif()
    else()
        target_compile_options(${target} PRIVATE
            -Wall -Wextra -Wpedantic -Wshadow
            -Wstrict-prototypes -Wmissing-prototypes)
        if(QUIREWISE_GEOMETRY_WARNINGS_AS_ERRORS)
            target_compile_options(${target} PRIVATE -Werror)
        endif()
    endif()
endfunction()

if(NOT MSVC)
    target_compile_options(quirewise_geometry PRIVATE -Wconversion -Wsign-conversion)
endif()
qwg_apply_warnings(quirewise_geometry)

install(TARGETS quirewise_geometry EXPORT QuirewiseGeometryTargets
    ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
    INCLUDES DESTINATION ${CMAKE_INSTALL_INCLUDEDIR})
install(FILES include/quirewise/geometry/geometry.h
    DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}/quirewise/geometry)
install(EXPORT QuirewiseGeometryTargets
    NAMESPACE Quirewise::
    FILE QuirewiseGeometryTargets.cmake
    DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/QuirewiseGeometry)

configure_package_config_file(
    "${CMAKE_CURRENT_SOURCE_DIR}/cmake/QuirewiseGeometryConfig.cmake.in"
    "${CMAKE_CURRENT_BINARY_DIR}/QuirewiseGeometryConfig.cmake"
    INSTALL_DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/QuirewiseGeometry)
write_basic_package_version_file(
    "${CMAKE_CURRENT_BINARY_DIR}/QuirewiseGeometryConfigVersion.cmake"
    VERSION ${PROJECT_VERSION}
    COMPATIBILITY SameMajorVersion)
install(FILES
    "${CMAKE_CURRENT_BINARY_DIR}/QuirewiseGeometryConfig.cmake"
    "${CMAKE_CURRENT_BINARY_DIR}/QuirewiseGeometryConfigVersion.cmake"
    DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/QuirewiseGeometry)

install(FILES README.md CHANGELOG.md VERSION LICENSE
    DESTINATION ${CMAKE_INSTALL_DATAROOTDIR}/doc/quirewise-geometry)
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/docs")
    install(DIRECTORY docs/ DESTINATION ${CMAKE_INSTALL_DATAROOTDIR}/doc/quirewise-geometry)
endif()

if(BUILD_TESTING)
    function(qwg_test name source)
        add_executable(${name} ${source})
        target_compile_features(${name} PRIVATE c_std_11)
        target_link_libraries(${name} PRIVATE Quirewise::Geometry)
        qwg_apply_warnings(${name})
        add_test(NAME ${name} COMMAND ${name})
    endfunction()

    qwg_test(quirewise_geometry_test tests/geometry_test.c)

    include(CheckLanguage)
    check_language(CXX)
    if(CMAKE_CXX_COMPILER)
        enable_language(CXX)
        add_executable(quirewise_geometry_cpp_test tests/cpp_test.cpp)
        target_compile_features(quirewise_geometry_cpp_test PRIVATE cxx_std_11)
        target_link_libraries(quirewise_geometry_cpp_test PRIVATE Quirewise::Geometry)
        add_test(NAME quirewise_geometry_cpp_test COMMAND quirewise_geometry_cpp_test)

        if(CMAKE_BUILD_TYPE)
            set(QWG_CTEST_BUILD_TYPE "${CMAKE_BUILD_TYPE}")
        else()
            set(QWG_CTEST_BUILD_TYPE "Debug")
        endif()
        add_test(NAME quirewise_geometry_install_consumer
            COMMAND ${CMAKE_COMMAND}
                "-DQUIREWISE_GEOMETRY_SOURCE_DIR=${CMAKE_CURRENT_SOURCE_DIR}"
                "-DQUIREWISE_GEOMETRY_BINARY_DIR=${CMAKE_CURRENT_BINARY_DIR}"
                "-DQUIREWISE_GEOMETRY_BUILD_TYPE=${QWG_CTEST_BUILD_TYPE}"
                "-DQUIREWISE_GEOMETRY_GENERATOR=${CMAKE_GENERATOR}"
                "-DQUIREWISE_GEOMETRY_C_COMPILER=${CMAKE_C_COMPILER}"
                "-DQUIREWISE_GEOMETRY_CXX_COMPILER=${CMAKE_CXX_COMPILER}"
                "-DQUIREWISE_GEOMETRY_EXPECT_SHARED=${QUIREWISE_GEOMETRY_BUILD_SHARED}"
                -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/install_consumer.cmake")
        set_tests_properties(quirewise_geometry_install_consumer PROPERTIES RUN_SERIAL TRUE)
    endif()
endif()

if(QUIREWISE_GEOMETRY_BUILD_EXAMPLES)
    add_executable(quirewise_geometry_quickstart examples/quickstart.c)
    target_compile_features(quirewise_geometry_quickstart PRIVATE c_std_11)
    target_link_libraries(quirewise_geometry_quickstart PRIVATE Quirewise::Geometry)
    qwg_apply_warnings(quirewise_geometry_quickstart)
endif()
