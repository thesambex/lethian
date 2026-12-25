set(GAME_SRC
    Main.cpp
    GameFramework.hpp
    GameFramework.cpp)

source_group("Game" FILES ${GAME_SRC})

add_executable(ToeGame
    WIN32
    ${GAME_SRC}
)

target_include_directories(ToeGame
    PRIVATE
    ${ENGINE_DIR})

target_link_libraries(ToeGame
    PRIVATE
    leth-core
    leth-windows
    leth-vulkan)
