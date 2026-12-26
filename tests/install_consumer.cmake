foreach(required_var
        QUIREWISE_GEOMETRY_SOURCE_DIR
        QUIREWISE_GEOMETRY_BINARY_DIR
        QUIREWISE_GEOMETRY_BUILD_TYPE
        QUIREWISE_GEOMETRY_GENERATOR)
    if(NOT DEFINED ${required_var} OR "${${required_var}}" STREQUAL "")
        message(FATAL_ERROR "install_consumer.cmake: ${required_var} is required")
    endif()
endforeach()

function(qwg_run_checked)
    execute_process(
        COMMAND ${ARGN}
        RESULT_VARIABLE run_result
        OUTPUT_VARIABLE run_output
        ERROR_VARIABLE run_error)
    if(NOT run_result EQUAL 0)
        message(FATAL_ERROR "command failed (${run_result}): ${ARGN}\n${run_output}\n${run_error}")
    endif()
endfunction()

set(prefix "${QUIREWISE_GEOMETRY_BINARY_DIR}/install-consumer/prefix")
set(consumer_build "${QUIREWISE_GEOMETRY_BINARY_DIR}/install-consumer/build")
set(consumer_source "${QUIREWISE_GEOMETRY_SOURCE_DIR}/tests/install")
file(REMOVE_RECURSE "${prefix}" "${consumer_build}")

qwg_run_checked("${CMAKE_COMMAND}" --install "${QUIREWISE_GEOMETRY_BINARY_DIR}"
    --prefix "${prefix}" --config "${QUIREWISE_GEOMETRY_BUILD_TYPE}")

if(NOT EXISTS "${prefix}/include/quirewise/geometry/geometry.h")
    message(FATAL_ERROR "installed geometry header is missing")
endif()
file(GLOB_RECURSE installed_files "${prefix}/*")
set(found_library FALSE)
foreach(installed_file ${installed_files})
    get_filename_component(installed_name "${installed_file}" NAME)
    if(installed_name MATCHES "quirewise_geometry")
        set(found_library TRUE)
    endif()
    if(installed_name MATCHES "^(lib)?quirewise_(core|types|pdf|ir|image)")
        message(FATAL_ERROR "unrelated Quirewise dependency leaked into Geometry installation: ${installed_file}")
    endif()
endforeach()
if(NOT found_library)
    message(FATAL_ERROR "installed quirewise_geometry library is missing")
endif()

set(configure_command
    "${CMAKE_COMMAND}" -S "${consumer_source}" -B "${consumer_build}"
    -G "${QUIREWISE_GEOMETRY_GENERATOR}"
    "-DCMAKE_BUILD_TYPE=${QUIREWISE_GEOMETRY_BUILD_TYPE}"
    "-DCMAKE_PREFIX_PATH=${prefix}")
if(QUIREWISE_GEOMETRY_C_COMPILER)
    list(APPEND configure_command "-DCMAKE_C_COMPILER=${QUIREWISE_GEOMETRY_C_COMPILER}")
endif()
if(QUIREWISE_GEOMETRY_CXX_COMPILER)
    list(APPEND configure_command "-DCMAKE_CXX_COMPILER=${QUIREWISE_GEOMETRY_CXX_COMPILER}")
endif()
qwg_run_checked(${configure_command})
qwg_run_checked("${CMAKE_COMMAND}" --build "${consumer_build}"
    --config "${QUIREWISE_GEOMETRY_BUILD_TYPE}")

if(UNIX AND NOT APPLE AND QUIREWISE_GEOMETRY_EXPECT_SHARED STREQUAL "ON")
    set(ENV{LD_LIBRARY_PATH} "${prefix}/lib:${prefix}/lib64:$ENV{LD_LIBRARY_PATH}")
endif()

foreach(consumer consumer_c consumer_cpp)
    find_program(exe NAMES ${consumer}
        PATHS "${consumer_build}" "${consumer_build}/${QUIREWISE_GEOMETRY_BUILD_TYPE}"
        NO_DEFAULT_PATH)
    if(NOT exe)
        message(FATAL_ERROR "${consumer} binary was not produced")
    endif()
    execute_process(COMMAND "${exe}" RESULT_VARIABLE run_result
        OUTPUT_VARIABLE run_output ERROR_VARIABLE run_error
        OUTPUT_STRIP_TRAILING_WHITESPACE)
    if(NOT run_result EQUAL 0)
        message(FATAL_ERROR "${consumer} failed (${run_result}): ${run_output}\n${run_error}")
    endif()
    message(STATUS "${run_output}")
endforeach()
message(STATUS "Geometry installed-package consumers passed from ${prefix}")
