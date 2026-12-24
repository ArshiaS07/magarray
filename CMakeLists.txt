# magarray: records what the magnetometer boards send, and reads the recordings.

cmake_minimum_required(VERSION 3.25)
project(magarray VERSION 0.1.0 LANGUAGES CXX)

# Directory scope: magarray's targets only, also when it is a subdirectory of another project.
set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(MAGARRAY_WARNINGS_AS_ERRORS "Treat warnings in magarray's own targets as errors" ${PROJECT_IS_TOP_LEVEL})
set(MAGARRAY_SANITIZERS "" CACHE STRING "Sanitizers for magarray's own targets, e.g. address,undefined")
option(MAGARRAY_BUILD_APPS "Build the programs (needs pl-record and Qt 6)" ${PROJECT_IS_TOP_LEVEL})
option(MAGARRAY_BUILD_TESTS "Build the tests (needs pl-record and GoogleTest)" ${PROJECT_IS_TOP_LEVEL})

# Linked PRIVATE into magarray's own targets.
add_library(magarray_options INTERFACE)
target_compile_options(magarray_options INTERFACE
    -Wall -Wextra -Wshadow -Wdouble-promotion -Wpedantic -Wconversion
    $<$<BOOL:${MAGARRAY_WARNINGS_AS_ERRORS}>:-Werror>)
if(MAGARRAY_SANITIZERS)
    target_compile_options(magarray_options INTERFACE
        -fsanitize=${MAGARRAY_SANITIZERS} -fno-sanitize-recover=all -fno-omit-frame-pointer)
    target_link_options(magarray_options INTERFACE -fsanitize=${MAGARRAY_SANITIZERS})
endif()

if(MAGARRAY_BUILD_TESTS)
    enable_testing()
    find_package(GTest REQUIRED)
    include(GoogleTest)
endif()

add_subdirectory(magarray)
if(MAGARRAY_BUILD_APPS OR MAGARRAY_BUILD_TESTS)
    add_subdirectory(external/pl-record EXCLUDE_FROM_ALL SYSTEM)
endif()
if(MAGARRAY_BUILD_APPS)
    add_subdirectory(apps)
endif()
if(MAGARRAY_BUILD_TESTS)
    add_subdirectory(tests)
endif()
