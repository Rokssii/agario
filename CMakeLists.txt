cmake_minimum_required(VERSION 3.28)
project(agar LANGUAGES CXX)

# -------- Глобальные настройки --------
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(MSVC)
    add_compile_options(/utf-8)
endif()

set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)

# Единый кэш FetchContent для всех режимов сборки (см. build.sh:
# build-каталоги раздельные, но _deps общий — не качаем Boost/SFML повторно)
set(FETCHCONTENT_BASE_DIR "${CMAKE_SOURCE_DIR}/build/_deps" CACHE PATH "" FORCE)

# -------- Опции --------
option(BUILD_SERVER "Build agar server" ON)
option(BUILD_CLIENT "Build agar client" ON)

if(NOT BUILD_SERVER AND NOT BUILD_CLIENT)
    message(FATAL_ERROR "Не выбрано ни одной цели: включите BUILD_SERVER и/или BUILD_CLIENT")
endif()

# -------- Общая библиотека --------
add_subdirectory(common)

# -------- Сервер --------
if(BUILD_SERVER)
    add_subdirectory(server)
endif()

# -------- Клиент --------
if(BUILD_CLIENT)
    add_subdirectory(client)
endif()

# Тест протокола не тянет ни SFML, ни Boost: его можно собрать отдельно.
option(BUILD_TESTS "Build protocol round-trip test" ON)
if(BUILD_TESTS)
    add_subdirectory(tests)
endif()