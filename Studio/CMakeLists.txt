set(STUDIO_SRC
    Main.cpp
    GameFramework.hpp
    GameFramework.cpp)

source_group("Studio" FILES ${STUDIO_SRC})

add_executable(LethianStudio
    WIN32
    ${STUDIO_SRC}
)

target_include_directories(LethianStudio
    PRIVATE
    ${ENGINE_DIR})

target_link_libraries(LethianStudio
    PRIVATE
    leth-core
    leth-windows
    leth-vulkan
	nlohmann_json::nlohmann_json)
