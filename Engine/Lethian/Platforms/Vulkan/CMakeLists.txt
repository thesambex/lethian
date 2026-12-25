find_package(Vulkan REQUIRED)

set(VULKAN_SRC
    VulkanApi.hpp
    Device.hpp
    Device.cpp
    RHIDriver.hpp
    RHIDriver.cpp
    Swapchain.hpp
    Swapchain.cpp
	Pipeline.hpp
	Pipeline.cpp
	Buffer.hpp
	Buffer.cpp
	CommandBuffer.hpp
	CommandBuffer.cpp
	Texture.hpp
	Texture.cpp
	SpriteRenderer.hpp
	SpriteRenderer.cpp
	ViewportTarget.hpp
	ViewportTarget.cpp)

source_group("Vulkan" FILES ${VULKAN_SRC})

find_program(SLANGC_EXECUTABLE slangc HINTS "$ENV{VULKAN_SDK}/Bin" REQUIRED)

set(SPRITE_SHADER ${CMAKE_CURRENT_SOURCE_DIR}/Shaders/Sprite.slang)
set(SHADER_BUILD_DIR ${CMAKE_CURRENT_BINARY_DIR}/shaders)
file(MAKE_DIRECTORY ${SHADER_BUILD_DIR})

add_custom_command(
    OUTPUT ${SHADER_BUILD_DIR}/SpriteVertex.h ${SHADER_BUILD_DIR}/SpriteFragment.h
    COMMAND ${SLANGC_EXECUTABLE} ${SPRITE_SHADER} -target spirv -entry vertexMain -stage vertex
            -source-embed-style u32 -source-embed-name SpriteVertexShader -o ${SHADER_BUILD_DIR}/SpriteVertex.h
    COMMAND ${SLANGC_EXECUTABLE} ${SPRITE_SHADER} -target spirv -entry fragmentMain -stage fragment
            -source-embed-style u32 -source-embed-name SpriteFragmentShader -o ${SHADER_BUILD_DIR}/SpriteFragment.h
    DEPENDS ${SPRITE_SHADER}
    VERBATIM)

list(APPEND VULKAN_SRC ${SHADER_BUILD_DIR}/SpriteVertex.h ${SHADER_BUILD_DIR}/SpriteFragment.h)

if(ENABLE_DLL)
    add_library(leth-vulkan
        SHARED
        ${VULKAN_SRC})

    target_compile_definitions(leth-vulkan
        PUBLIC ENABLE_DLL
        PRIVATE LETH_VULKAN_EXPORTS)
else()
    add_library(leth-vulkan
        STATIC
        ${VULKAN_SRC})
endif()

if(WIN32)
    target_compile_definitions(leth-vulkan
        PRIVATE
        VK_USE_PLATFORM_WIN32_KHR
        NOMINMAX
    )
endif()

target_include_directories(leth-vulkan
    PRIVATE
    ${ENGINE_DIR}
    ${SHADER_BUILD_DIR})

target_link_libraries(leth-vulkan
    PUBLIC
    Vulkan::Vulkan
    PRIVATE
    leth-core)
