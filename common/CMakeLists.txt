# Общий код клиента и сервера: разбор кадров, путь к exe и журнал.
# Библиотека статическая, чтобы учебный протокол не пришлось копировать в два проекта.
add_library(agar_common STATIC protocol.cpp paths.cpp journal.cpp)
target_include_directories(agar_common PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
