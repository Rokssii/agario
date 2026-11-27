# -------- Boost (FetchContent) --------
include(FetchContent)

set(BOOST_INCLUDE_LIBRARIES asio system)
set(BOOST_ENABLE_CMAKE ON)

FetchContent_Declare(
    Boost
    GIT_REPOSITORY https://github.com/boostorg/boost.git
    GIT_TAG        boost-1.92.0
    GIT_SHALLOW    TRUE
)
FetchContent_MakeAvailable(Boost)

# -------- MySQL Connector/C++ (системный пакет) --------
# Ожидается libmysqlcppconn-dev (Ubuntu: sudo apt install libmysqlcppconn-dev)
find_library(MYSQLCPPCONN_LIB NAMES mysqlcppconn REQUIRED)
find_path(MYSQLCPPCONN_INCLUDE_DIR NAMES mysql_driver.h REQUIRED)

# -------- Исполняемый файл --------
add_executable(agar_server
    main.cpp
    udp_server.cpp
    tcp_session.cpp
)
target_include_directories(agar_server PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}"
    "${MYSQLCPPCONN_INCLUDE_DIR}"
)
target_link_libraries(agar_server PRIVATE
    agar_common
    Boost::asio
    "${MYSQLCPPCONN_LIB}"
)