enable_language(C)  # for pl-serial
add_subdirectory(${PROJECT_SOURCE_DIR}/external/pl-serial ${PROJECT_BINARY_DIR}/external/pl-serial
    EXCLUDE_FROM_ALL SYSTEM)

add_library(magarray_serial_port STATIC serial_port.cpp)
target_link_libraries(magarray_serial_port
    PUBLIC magarray::raw_file
    PRIVATE pl::serial_posix magarray_options)

add_executable(magarray-record record.cpp)
target_compile_definitions(magarray-record PRIVATE MAGARRAY_VERSION="${PROJECT_VERSION}")
target_link_libraries(magarray-record PRIVATE magarray_serial_port magarray_options)

add_library(magarray_recording STATIC recording.cpp)
target_link_libraries(magarray_recording
    PUBLIC magarray::decoder magarray::raw_file
    PRIVATE magarray_options)

if(MAGARRAY_BUILD_TESTS)
    add_executable(magarray_serial_port_test serial_port.test.cpp)
    target_link_libraries(magarray_serial_port_test PRIVATE
        magarray_serial_port magarray_options GTest::gmock_main)
    gtest_discover_tests(magarray_serial_port_test PROPERTIES TIMEOUT 60)
endif()
