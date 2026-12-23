enable_language(C)  # for pl-serial
add_subdirectory(${PROJECT_SOURCE_DIR}/external/pl-serial ${PROJECT_BINARY_DIR}/external/pl-serial
    EXCLUDE_FROM_ALL SYSTEM)

add_library(magarray_serial_port STATIC serial_port.cpp)
target_link_libraries(magarray_serial_port
    PUBLIC magarray::raw_file
    PRIVATE pl::serial_posix magarray_options)
