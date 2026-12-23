find_package(Qt6 REQUIRED COMPONENTS Widgets)

add_library(magarray_view STATIC
    board_view.cpp inspector.cpp looks.cpp player.cpp plot.cpp sensor_table.cpp text.cpp theme.cpp
    timeline.cpp traces.cpp)
set_target_properties(magarray_view PROPERTIES AUTOMOC ON)
target_link_libraries(magarray_view
    PUBLIC magarray_recording magarray::monitor Qt6::Widgets
    PRIVATE magarray_options)

if(MAGARRAY_BUILD_TESTS)
    add_executable(magarray_view_test
        inspector.test.cpp looks.test.cpp player.test.cpp plot.test.cpp text.test.cpp
        traces.test.cpp)
    target_link_libraries(magarray_view_test PRIVATE
        magarray_view magarray_options GTest::gmock_main)
    gtest_discover_tests(magarray_view_test)
endif()
