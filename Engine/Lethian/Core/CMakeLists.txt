FetchContent_Declare(
    spdlog
    GIT_REPOSITORY https://github.com/gabime/spdlog.git
    GIT_TAG v1.17.0
)

set(SPDLOG_INSTALL ON CACHE BOOL "" FORCE)
FetchContent_MakeAvailable(spdlog)

set(CORE_SRC
    CoreApi.hpp
    Defines.hpp)

source_group("Core" FILES ${CORE_SRC})

set(ASSET_SRC
    Assets/Asset.hpp
    Assets/Asset.cpp
    Assets/PakReader.hpp
    Assets/PakReader.cpp)

if(WIN32)
    list(APPEND ASSET_SRC
        Assets/WinPakReader.hpp
        Assets/WinPakReader.cpp)
endif()

source_group("Core/Assets" FILES ${ASSET_SRC})

set(ENGINE_SRC
    Engine/EngineFramework.hpp
    Engine/EngineFramework.cpp)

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

set(RHI_SRC
    RHI/Device.hpp
    RHI/RHIDriver.hpp
    RHI/RHIDriver.cpp
	RHI/Swapchain.hpp
	RHI/ShaderRegistry.hpp
	RHI/ShaderRegistry.cpp
	RHI/Shader.hpp
	RHI/Shader.cpp
	RHI/CommandBuffer.hpp)

source_group("Core/RHI" FILES ${RHI_SRC})

if(ENABLE_DLL)
    add_library(leth-core
        SHARED
        ${ASSET_SRC}
        ${CORE_SRC}
        ${PLATFORM_SRC}
        ${ENGINE_SRC}
        ${UTILS_SRC}
        ${RHI_SRC})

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
        ${RHI_SRC})
endif()

target_include_directories(leth-core
    PRIVATE
    ${VENDOR_DIR}/lz4/include
    ${ENGINE_DIR})

target_link_directories(leth-core
    PRIVATE
    ${VENDOR_DIR}/lz4/lib)

target_link_libraries(leth-core
    PRIVATE
    liblz4
    PUBLIC
    spdlog::spdlog)
