add_library(magarray_raw_file STATIC raw_file.cpp)
add_library(magarray::raw_file ALIAS magarray_raw_file)
target_include_directories(magarray_raw_file PUBLIC ${PROJECT_SOURCE_DIR})
target_compile_features(magarray_raw_file PUBLIC cxx_std_23)
target_link_libraries(magarray_raw_file PRIVATE magarray_options)

if(MAGARRAY_BUILD_TESTS)
    add_executable(magarray_raw_file_test raw_file.test.cpp)
    target_link_libraries(magarray_raw_file_test PRIVATE
        magarray::raw_file magarray_options GTest::gmock_main)
    gtest_discover_tests(magarray_raw_file_test)
endif()
