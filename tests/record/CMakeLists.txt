add_executable(magarray_record_test driver.cpp)
target_compile_definitions(magarray_record_test PRIVATE
    MAGARRAY_RECORD="$<TARGET_FILE:magarray-record>")
target_link_libraries(magarray_record_test PRIVATE
    magarray::raw_file magarray_options GTest::gmock_main)
gtest_discover_tests(magarray_record_test PROPERTIES TIMEOUT 20)
