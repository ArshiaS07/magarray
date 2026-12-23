find_package(Qt6 REQUIRED COMPONENTS Widgets)

add_library(magarray_view STATIC
    board_view.cpp inspector.cpp looks.cpp player.cpp plot.cpp sensor_table.cpp text.cpp theme.cpp
    timeline.cpp traces.cpp window.cpp)
set_target_properties(magarray_view PROPERTIES AUTOMOC ON)
target_link_libraries(magarray_view
    PUBLIC magarray_recording magarray::monitor Qt6::Widgets
    PRIVATE magarray_options)

add_executable(magarray-view main.cpp)
set_target_properties(magarray-view PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY ${PROJECT_BINARY_DIR}/apps)  # beside the other programs
target_link_libraries(magarray-view PRIVATE magarray_view magarray_options)

if(MAGARRAY_BUILD_TESTS)
    find_package(Qt6 REQUIRED COMPONENTS Test)
    add_executable(magarray_view_test
        inspector.test.cpp looks.test.cpp player.test.cpp plot.test.cpp text.test.cpp
        traces.test.cpp window.test.cpp)
    target_compile_definitions(magarray_view_test PRIVATE
        MAGARRAY_TESTDATA="${PROJECT_SOURCE_DIR}/testdata")
    target_link_libraries(magarray_view_test PRIVATE
        magarray_view magarray_options Qt6::Test GTest::gmock)
    gtest_discover_tests(magarray_view_test)
endif()
