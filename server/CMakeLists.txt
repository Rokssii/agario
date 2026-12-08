# -------- Boost (FetchContent) --------
include(FetchContent)

set(BOOST_INCLUDE_LIBRARIES asio system)
set(BOOST_ENABLE_CMAKE ON)

# Архив, а не git-клон суперпроекта. Клон запускает
# `git submodule update --recursive` и качает все библиотеки Boost,
# поэтому конфигурация в Visual Studio не заканчивается и цели не появляются.
FetchContent_Declare(
    Boost
    URL https://github.com/boostorg/boost/releases/download/boost-1.92.0/boost-1.92.0-cmake.tar.xz
    URL_HASH SHA256=9bed76128d4e46755dbe818487788c6fceb6f72b378f4daa49b7e1e600d9088d
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE
)
FetchContent_MakeAvailable(Boost)

# -------- Исполняемый файл --------
add_executable(agar_server
    main.cpp
    game.cpp
    records.cpp
    udp_server.cpp
    tcp_session.cpp
)
target_include_directories(agar_server PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}"
)
target_link_libraries(agar_server PRIVATE
    agar_common
    Boost::asio
)