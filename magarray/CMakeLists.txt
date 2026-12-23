# magarray_add_part(<name> <source>...): the library magarray::<name>. Every source has its unit test
# beside it, <source>.test.cpp, and these become one program.
function(magarray_add_part name)
    add_library(magarray_${name} STATIC ${ARGN})
    add_library(magarray::${name} ALIAS magarray_${name})
    target_include_directories(magarray_${name} PUBLIC ${PROJECT_SOURCE_DIR})
    target_compile_features(magarray_${name} PUBLIC cxx_std_23)
    target_link_libraries(magarray_${name} PRIVATE magarray_options)

    if(MAGARRAY_BUILD_TESTS)
        list(TRANSFORM ARGN REPLACE "\\.cpp$" ".test.cpp" OUTPUT_VARIABLE tests)
        add_executable(magarray_${name}_test ${tests})
        target_link_libraries(magarray_${name}_test PRIVATE
            magarray::${name} magarray_options GTest::gmock_main)
        gtest_discover_tests(magarray_${name}_test)
    endif()
endfunction()

# The decoder needs the standard library only. That it cannot open a file or a port is the reason why
# raw_file is a library of its own.
magarray_add_part(decoder frames.cpp scans.cpp)
magarray_add_part(raw_file raw_file.cpp)
magarray_add_part(monitor monitor.cpp)
target_link_libraries(magarray_monitor PUBLIC magarray::decoder)
