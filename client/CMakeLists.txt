# -------- SFML (FetchContent) --------
include(FetchContent)

FetchContent_Declare(SFML
    GIT_REPOSITORY https://github.com/SFML/SFML.git
    GIT_TAG        3.1.0
    GIT_SHALLOW    ON
)
FetchContent_MakeAvailable(SFML)

# -------- Исполняемый файл --------
add_executable(agar_client
    main.cpp
    client.cpp
    app.cpp
    world_view.cpp
    i18n.cpp
    theme.cpp
    settings.cpp
)
target_include_directories(agar_client PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")

# Окно SFML — это и есть интерфейс. Подсистема CONSOLE заставляет Windows
# открывать ещё и чёрное окно командной строки рядом с игрой.
# WIN32_EXECUTABLE переключает клиент на WINDOWS: при запуске exe консоли нет.
# Точка входа остаётся main(), а не WinMain: MSVC для оконной подсистемы
# иначе ищет WinMain, поэтому вход явно указывает на mainCRTStartup.
# Сервер консоль сохраняет: ему некуда вывести порты, кроме терминала.
if(WIN32)
    set_target_properties(agar_client PROPERTIES WIN32_EXECUTABLE TRUE)
endif()
if(MSVC)
    target_link_options(agar_client PRIVATE "/ENTRY:mainCRTStartup")
endif()

target_link_libraries(agar_client PRIVATE
    agar_common
    SFML::Graphics
    SFML::Network
    SFML::Window
    SFML::System
)
