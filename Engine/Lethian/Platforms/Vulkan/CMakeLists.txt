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
    ${ENGINE_DIR})

target_link_libraries(leth-vulkan
    PUBLIC
    Vulkan::Vulkan
    PRIVATE
    leth-core)

find_program(SLANGC_EXECUTABLE slangc HINTS "$ENV{VULKAN_SDK}/Bin" REQUIRED)

set(SPRITE_SHADER ${CMAKE_CURRENT_SOURCE_DIR}/Shaders/Sprite.slang)
set(SHADER_BUILD_DIR ${CMAKE_CURRENT_BINARY_DIR}/shaders)
set(SHADER_OUTPUT_DIR ${CMAKE_RUNTIME_OUTPUT_DIRECTORY}/shaders)

get_property(IS_MULTI_CONFIG GLOBAL PROPERTY GENERATOR_IS_MULTI_CONFIG)
if(IS_MULTI_CONFIG)
    set(SHADER_OUTPUT_DIR ${CMAKE_RUNTIME_OUTPUT_DIRECTORY}/$<CONFIG>/shaders)
endif()

file(MAKE_DIRECTORY ${SHADER_BUILD_DIR})

add_custom_command(
    OUTPUT ${SHADER_BUILD_DIR}/sprite.vert.spv ${SHADER_BUILD_DIR}/sprite.frag.spv
    COMMAND ${SLANGC_EXECUTABLE} ${SPRITE_SHADER} -target spirv -entry vertexMain -stage vertex
            -o ${SHADER_BUILD_DIR}/sprite.vert.spv
    COMMAND ${SLANGC_EXECUTABLE} ${SPRITE_SHADER} -target spirv -entry fragmentMain -stage fragment
            -o ${SHADER_BUILD_DIR}/sprite.frag.spv
    DEPENDS ${SPRITE_SHADER}
    VERBATIM)

add_custom_target(leth-shaders
    COMMAND ${CMAKE_COMMAND} -E make_directory ${SHADER_OUTPUT_DIR}
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
            ${SHADER_BUILD_DIR}/sprite.vert.spv ${SHADER_BUILD_DIR}/sprite.frag.spv ${SHADER_OUTPUT_DIR}
    DEPENDS ${SHADER_BUILD_DIR}/sprite.vert.spv ${SHADER_BUILD_DIR}/sprite.frag.spv
    VERBATIM)

add_dependencies(leth-vulkan leth-shaders)
