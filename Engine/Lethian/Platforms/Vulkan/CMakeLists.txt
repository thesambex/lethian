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
