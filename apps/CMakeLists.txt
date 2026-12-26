add_library(magarray_recording STATIC arguments.cpp recording.cpp)
target_link_libraries(magarray_recording
    PUBLIC magarray::decoder pl::record
    PRIVATE magarray_options)

add_executable(magarray-info info.cpp)
target_link_libraries(magarray-info PRIVATE magarray_recording magarray::monitor magarray_options)

if(MAGARRAY_BUILD_TESTS)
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
