add_library(agar_common STATIC protocol.cpp)
target_include_directories(agar_common PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")