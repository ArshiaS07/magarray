# Each folder is one test of the parts together, <name>/driver.cpp.

add_executable(magarray_captures_test captures/driver.cpp)
target_compile_definitions(magarray_captures_test PRIVATE
    MAGARRAY_TESTDATA="${PROJECT_SOURCE_DIR}/testdata")
target_link_libraries(magarray_captures_test PRIVATE
    magarray::monitor magarray::raw_file magarray_options GTest::gmock_main)
gtest_discover_tests(magarray_captures_test)

if(MAGARRAY_BUILD_APPS)
    add_executable(magarray_record_test record/driver.cpp)
    target_compile_definitions(magarray_record_test PRIVATE
        MAGARRAY_RECORD="$<TARGET_FILE:magarray-record>")
    target_link_libraries(magarray_record_test PRIVATE
        magarray::raw_file magarray_options GTest::gmock_main)
    gtest_discover_tests(magarray_record_test PROPERTIES TIMEOUT 20)
endif()
