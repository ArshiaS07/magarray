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

add_executable(magarray-info info.cpp)
target_link_libraries(magarray-info PRIVATE magarray_recording magarray::monitor magarray_options)

if(MAGARRAY_BUILD_TESTS)
    add_executable(magarray_serial_port_test serial_port.test.cpp)
    target_link_libraries(magarray_serial_port_test PRIVATE
        magarray_serial_port magarray_options GTest::gmock_main)
    gtest_discover_tests(magarray_serial_port_test PROPERTIES TIMEOUT 60)

    function(magarray_info_test name expected)
        add_test(NAME Info.${name} COMMAND magarray-info ${ARGN})
        set_tests_properties(Info.${name} PROPERTIES PASS_REGULAR_EXPRESSION "${expected}")
    endfunction()
    set(captures ${PROJECT_SOURCE_DIR}/testdata)
    magarray_info_test(ShowsABoard "board 1 on channel 2: 191 scans in 2.3 s"
        ${captures}/board1-channel2.bsr)
    magarray_info_test(TakesAnotherScale " 0     40.4       -     -     -     117.7"
        --counts-per-gauss 4000 ${captures}/board1-channel2.bsr)
    magarray_info_test(SaysWhatIsWrongWithASensor "12     .*saturated in 1" ${captures}/overflow.bsr)
    magarray_info_test(SaysThatNoBoardIsThere "0 scans.*No board" ${captures}/lost-link.bsr)
    magarray_info_test(SaysThatAFileIsMissing "cannot be opened" no-such-file.bsr)
    magarray_info_test(RefusesAWrongScale "usage:" --counts-per-gauss 0 file.bsr)
    magarray_info_test(RefusesAnUnknownOption "usage:" --speed file.bsr)
endif()

add_subdirectory(view)
