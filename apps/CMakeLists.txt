add_library(magarray_recording STATIC arguments.cpp recording.cpp table.cpp)
target_link_libraries(magarray_recording
    PUBLIC magarray::decoder pl::record
    PRIVATE magarray_options)

add_executable(magarray-info info.cpp)
target_link_libraries(magarray-info PRIVATE magarray_recording magarray::monitor magarray_options)

add_executable(magarray-decode decode.cpp)
target_link_libraries(magarray-decode PRIVATE magarray_recording magarray_options)

if(MAGARRAY_BUILD_TESTS)
    add_executable(magarray_table_test table.test.cpp)
    target_link_libraries(magarray_table_test PRIVATE
        magarray_recording magarray_options GTest::gmock_main)
    gtest_discover_tests(magarray_table_test)

    function(magarray_info_test name expected)
        add_test(NAME Info.${name} COMMAND magarray-info ${ARGN})
        set_tests_properties(Info.${name} PROPERTIES PASS_REGULAR_EXPRESSION "${expected}")
    endfunction()
    function(magarray_decode_test name expected)
        add_test(NAME Decode.${name} COMMAND magarray-decode ${ARGN})
        set_tests_properties(Decode.${name} PROPERTIES PASS_REGULAR_EXPRESSION "${expected}")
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

    magarray_decode_test(SaysWhatIsInTheTable
        "started: 20[-0-9]+ [:0-9]+ UTC.*scans: 191.*lost scans: 0.*damaged messages: 0.*rows: [0-9]+.*repeated: [0-9]+.*torn: [0-9]+"
        ${captures}/board1-channel2.bsr)
    magarray_decode_test(MarksWhatIsClipped "clipped: [1-9]" ${captures}/overflow.bsr)
    magarray_decode_test(SaysThatNoBoardIsThere "no scan in" ${captures}/lost-link.bsr)
    magarray_decode_test(SaysThatAFileIsMissing "cannot be opened" no-such-file.bsr)
    magarray_decode_test(RefusesAnUnknownOption "usage:" --speed file.bsr)
endif()

add_subdirectory(view)
