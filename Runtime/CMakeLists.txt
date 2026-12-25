set(RUNTIME_SRC
    Main.cpp
    GameRuntime.hpp
    GameRuntime.cpp)

source_group("Runtime" FILES ${RUNTIME_SRC})

add_executable(LethianGame
    WIN32
    ${RUNTIME_SRC})

target_include_directories(LethianGame
    PRIVATE
    ${ENGINE_DIR})

target_compile_definitions(LethianGame
    PRIVATE
    NOMINMAX)

target_link_libraries(LethianGame
    PRIVATE
    leth-core
    leth-windows
    leth-vulkan)
