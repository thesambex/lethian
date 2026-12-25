include(FetchContent)
find_package(Vulkan REQUIRED)

FetchContent_Declare(dear_imgui GIT_REPOSITORY https://github.com/ocornut/imgui.git GIT_TAG v1.93.1-docking)
FetchContent_MakeAvailable(dear_imgui)

set(STUDIO_SRC
    Main.cpp
    GameFramework.hpp
    GameFramework.cpp
    Deploy/CookJob.hpp
    Deploy/CookJob.cpp
    Project/ProjectDialog.hpp
    Project/ProjectDialog.cpp
    Project/ProjectSession.hpp
    Project/ProjectSession.cpp)

source_group("Studio" FILES ${STUDIO_SRC})

set(PRESENTATION_SRC
    Presentation/StudioWindow.hpp
    Presentation/StudioWindow.cpp
    Presentation/AssetPanel.hpp
    Presentation/AssetPanel.cpp)

source_group("Presentation" FILES ${PRESENTATION_SRC})

file(GLOB IMGUI_CORE "${dear_imgui_SOURCE_DIR}/*.cpp")
add_library(dear_imgui STATIC ${IMGUI_CORE} "${dear_imgui_SOURCE_DIR}/backends/imgui_impl_win32.cpp" "${dear_imgui_SOURCE_DIR}/backends/imgui_impl_vulkan.cpp")
target_include_directories(dear_imgui PUBLIC "${dear_imgui_SOURCE_DIR}" "${dear_imgui_SOURCE_DIR}/backends")
target_link_libraries(dear_imgui PUBLIC Vulkan::Vulkan)

add_executable(LethianStudio
    WIN32
    ${STUDIO_SRC}
	${PRESENTATION_SRC}
)

target_include_directories(LethianStudio
    PRIVATE
    ${ENGINE_DIR})

target_compile_definitions(LethianStudio
    PRIVATE
    VK_USE_PLATFORM_WIN32_KHR
    NOMINMAX)

target_link_libraries(LethianStudio
    PRIVATE
    leth-core
    leth-windows
    leth-vulkan
    leth-cook
    nlohmann_json::nlohmann_json
    dear_imgui)

set(LETH_PROJECT_DIR "" CACHE PATH "Project opened by the Studio when debugging")
if(LETH_PROJECT_DIR)
    set_target_properties(LethianStudio PROPERTIES
        VS_DEBUGGER_COMMAND_ARGUMENTS "--project \"${LETH_PROJECT_DIR}\"")
endif()
