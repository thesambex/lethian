FetchContent_Declare(
    spdlog
    GIT_REPOSITORY https://github.com/gabime/spdlog.git
    GIT_TAG v1.17.0
)

set(SPDLOG_INSTALL ON CACHE BOOL "" FORCE)
FetchContent_MakeAvailable(spdlog)

FetchContent_Declare(
    EnTT
    GIT_REPOSITORY https://github.com/skypjack/entt.git
    GIT_TAG v4.0.0
    GIT_SHALLOW TRUE
    SYSTEM
)

FetchContent_MakeAvailable(EnTT)

FetchContent_Declare(
    box2d
    GIT_REPOSITORY https://github.com/erincatto/box2d.git
    GIT_TAG v3.2.0
    GIT_SHALLOW TRUE
)

FetchContent_MakeAvailable(box2d)

FetchContent_Declare(
    sol2
    GIT_REPOSITORY https://github.com/ThePhD/sol2.git
    GIT_TAG v3.3.0
)
FetchContent_MakeAvailable(sol2)

FetchContent_Declare(
    lua
    URL https://www.lua.org/ftp/lua-5.4.8.tar.gz
    URL_HASH SHA256=4f18ddae154e793e46eeab727c59ef1c0c0c2b744e7b94219710d76f530629ae
)
FetchContent_MakeAvailable(lua)

file(GLOB LUA_SRC "${lua_SOURCE_DIR}/src/*.c")
list(REMOVE_ITEM LUA_SRC "${lua_SOURCE_DIR}/src/lua.c" "${lua_SOURCE_DIR}/src/luac.c")
add_library(lua STATIC ${LUA_SRC})
target_include_directories(lua SYSTEM PUBLIC "${lua_SOURCE_DIR}/src")

set(CORE_SRC
    CoreApi.hpp
    Defines.hpp)

source_group("Core" FILES ${CORE_SRC})

set(ASSET_SRC
    Assets/Asset.hpp
    Assets/Asset.cpp
    Assets/Image.hpp
    Assets/Texture.hpp
    Assets/Texture.cpp
    Assets/TextureLoader.hpp
    Assets/TextureLoader.cpp
    Assets/Dds.hpp
    Assets/Dds.cpp
    Assets/JsonText.hpp
    Assets/TextureSources.hpp
    Assets/TileAssets.hpp
    Assets/TileAssets.cpp
    Assets/TiledLoader.hpp
    Assets/TiledLoader.cpp
    Assets/SceneLoader.hpp
    Assets/SceneLoader.cpp)

source_group("Core/Assets" FILES ${ASSET_SRC})

set(CONFIG_SRC
    Config/ConfigSource.hpp
    Config/ConfigSource.cpp
    Config/FileConfigSource.hpp
    Config/FileConfigSource.cpp
    Config/ConfigProvider.hpp
    Config/ConfigProvider.cpp
    Config/EngineConfig.hpp
    Config/EngineConfig.cpp)

source_group("Core/Config" FILES ${CONFIG_SRC})

set(ENGINE_SRC
    Engine/EngineFramework.hpp
    Engine/EngineFramework.cpp
    Engine/GameMetaLoader.hpp
    Engine/GameMetaLoader.cpp
    Engine/GameInstance.hpp
    Engine/GameInstance.cpp)

source_group("Core/Engine" FILES ${ENGINE_SRC})

set(PLATFORM_SRC
    Platform/Display.hpp
    Platform/Input.hpp
    Platform/Input.cpp)

source_group("Core/Platform" FILES ${PLATFORM_SRC})

set(SCRIPT_SRC
    Script/ScriptRuntime.hpp
    Script/ScriptRuntime.cpp)

source_group("Core/Script" FILES ${SCRIPT_SRC})

if (MSVC)
    set_source_files_properties(Script/ScriptRuntime.cpp PROPERTIES COMPILE_OPTIONS /bigobj)
endif ()

set(REFLECTION_SRC
    Reflection/Reflection.hpp
    Reflection/Reflection.cpp)

source_group("Core/Reflection" FILES ${REFLECTION_SRC})

set(UTILS_SRC
    Utils/Logger.hpp
    Utils/Logger.cpp
    Utils/FileSystem.hpp
    Utils/FileSystem.cpp)

source_group("Core/Utils" FILES ${UTILS_SRC})

set(MATH_SRC
    Math/Rect2D.hpp
    Math/Vector2.hpp
    Math/Vector3.hpp)

source_group("Core/Math" FILES ${MATH_SRC})

set(SCENE_2D
    Scene/2D/Tiles.hpp
    Scene/2D/Tiles.cpp
    Scene/2D/Scene2d.hpp
    Scene/2D/Scene2d.cpp
    Scene/2D/Components2D.hpp
    Scene/2D/Components2D.cpp
    Scene/2D/Physics2D.hpp
    Scene/2D/Physics2D.cpp
    Scene/2D/Camera2D.hpp
    Scene/2D/Camera2D.cpp
    Scene/2D/Renderer2D.hpp
    Scene/2D/Renderer2D.cpp)

source_group("Core/Scene/2D" FILES ${SCENE_2D})

set(RHI_SRC
    RHI/Device.hpp
    RHI/RHIDriver.hpp
    RHI/RHIDriver.cpp
    RHI/Sprite.hpp
    RHI/Swapchain.hpp
    RHI/ShaderRegistry.hpp
    RHI/ShaderRegistry.cpp
    RHI/Shader.hpp
    RHI/Shader.cpp
    RHI/CommandBuffer.hpp)

source_group("Core/RHI" FILES ${RHI_SRC})

set(FILESYSTEM_SRC
    Filesystem/FileData.hpp
    Filesystem/FileSource.hpp
    Filesystem/PlatformStorage.hpp
    Filesystem/PakSource.hpp
    Filesystem/PakSource.cpp
    Filesystem/VirtualFileSystem.hpp
    Filesystem/VirtualFileSystem.cpp)

source_group("Core/Filesystem" FILES ${FILESYSTEM_SRC})

if(ENABLE_DLL)
    add_library(leth-core
        SHARED
        ${ASSET_SRC}
        ${CORE_SRC}
        ${CONFIG_SRC}
        ${PLATFORM_SRC}
        ${SCRIPT_SRC}
        ${ENGINE_SRC}
        ${REFLECTION_SRC}
        ${UTILS_SRC}
        ${RHI_SRC}
        ${MATH_SRC}
        ${SCENE_2D}
        ${FILESYSTEM_SRC})

    target_compile_definitions(leth-core
        PUBLIC ENABLE_DLL
        PRIVATE LETH_CORE_EXPORTS)
else()
    add_library(leth-core
        STATIC
        ${ASSET_SRC}
        ${CORE_SRC}
        ${CONFIG_SRC}
        ${PLATFORM_SRC}
        ${SCRIPT_SRC}
        ${ENGINE_SRC}
        ${REFLECTION_SRC}
        ${UTILS_SRC}
        ${RHI_SRC}
        ${MATH_SRC}
        ${SCENE_2D}
        ${FILESYSTEM_SRC})
endif()

target_include_directories(leth-core
    PRIVATE
    ${ENGINE_DIR})

target_link_libraries(leth-core
    PUBLIC spdlog::spdlog EnTT::EnTT
    PRIVATE liblz4 nlohmann_json::nlohmann_json box2d sol2 lua)

target_precompile_headers(leth-core
    PRIVATE
    CoreApi.hpp
    Defines.hpp
    Utils/Logger.hpp
    <memory>
    <string_view>
    <vector>
)
