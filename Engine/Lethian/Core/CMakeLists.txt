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
    Assets/TiledLoader.hpp
    Assets/TiledLoader.cpp
    Assets/SceneLoader.hpp
    Assets/SceneLoader.cpp)

source_group("Core/Assets" FILES ${ASSET_SRC})

set(ENGINE_SRC
    Engine/EngineFramework.hpp
    Engine/EngineFramework.cpp
    Engine/GameMetaLoader.hpp
    Engine/GameMetaLoader.cpp
    Engine/GameInstance.hpp
    Engine/GameInstance.cpp)

source_group("Core/Engine" FILES ${ENGINE_SRC})

set(PLATFORM_SRC
    Platform/Display.hpp)

source_group("Core/Platform" FILES ${PLATFORM_SRC})

set(UTILS_SRC
    Utils/Logger.hpp
    Utils/Logger.cpp
    Utils/FileSystem.hpp
    Utils/FileSystem.cpp)

source_group("Core/Utils" FILES ${UTILS_SRC})

set(MATH_SRC
    Math/Vector2.hpp)

source_group("Core/Math" FILES ${MATH_SRC})

set(SCENE_2D
    Scene/2D/Tiles.hpp
    Scene/2D/Tiles.cpp
    Scene/2D/Scene2d.hpp
    Scene/2D/Scene2d.cpp
    Scene/2D/Components2D.hpp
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
        ${PLATFORM_SRC}
        ${ENGINE_SRC}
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
        ${PLATFORM_SRC}
        ${ENGINE_SRC}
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
    PRIVATE liblz4 nlohmann_json::nlohmann_json box2d)
