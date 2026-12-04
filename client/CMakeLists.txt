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
)
target_include_directories(agar_client PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(agar_client PRIVATE
    agar_common
    SFML::Graphics
    SFML::Network
    SFML::Window
    SFML::System
)
