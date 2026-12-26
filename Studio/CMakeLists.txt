include(FetchContent)
find_package(Vulkan REQUIRED)

FetchContent_Declare(dear_imgui GIT_REPOSITORY https://github.com/ocornut/imgui.git GIT_TAG v1.93.1-docking)
FetchContent_MakeAvailable(dear_imgui)

FetchContent_Declare(im_gizmo GIT_REPOSITORY https://github.com/CedricGuillemet/ImGuizmo.git GIT_TAG 1.10)
FetchContent_MakeAvailable(im_gizmo)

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
    Presentation/AssetPanel.cpp
    Presentation/PreviewTexture.hpp
    Presentation/PreviewTexture.cpp
    Presentation/ScenePanel.hpp
    Presentation/ScenePanel.cpp
    Presentation/LayersPanel.hpp
    Presentation/LayersPanel.cpp
    Presentation/TileSetPanel.hpp
    Presentation/TileSetPanel.cpp
    Presentation/LogPanel.hpp
    Presentation/LogPanel.cpp)

source_group("Presentation" FILES ${PRESENTATION_SRC})

set(EDITOR_SRC
    Editor/SceneDocument.hpp
    Editor/SceneDocument.cpp
    Editor/Inspector.hpp
    Editor/Inspector.cpp
    Editor/DebugOverlay.hpp
    Editor/DebugOverlay.cpp
    Editor/ViewportEditor.hpp
    Editor/ViewportEditor.cpp
    Editor/ViewTransform.hpp
    Editor/TileBrush.hpp
    Editor/LogSink.hpp
    Editor/LogSink.cpp)

source_group("Editor" FILES ${EDITOR_SRC})

file(GLOB IMGUI_CORE "${dear_imgui_SOURCE_DIR}/*.cpp")
add_library(dear_imgui STATIC ${IMGUI_CORE} "${dear_imgui_SOURCE_DIR}/backends/imgui_impl_win32.cpp" "${dear_imgui_SOURCE_DIR}/backends/imgui_impl_vulkan.cpp" "${dear_imgui_SOURCE_DIR}/misc/cpp/imgui_stdlib.cpp")
target_include_directories(dear_imgui PUBLIC "${dear_imgui_SOURCE_DIR}" "${dear_imgui_SOURCE_DIR}/backends" "${dear_imgui_SOURCE_DIR}/misc/cpp")
target_link_libraries(dear_imgui PUBLIC Vulkan::Vulkan)
target_link_libraries(imguizmo PUBLIC dear_imgui)

add_executable(LethianStudio
    WIN32
    ${STUDIO_SRC}
    ${PRESENTATION_SRC}
    ${EDITOR_SRC}
)

set(GAME_CONFIG ${CMAKE_CURRENT_SOURCE_DIR}/game.config)

add_custom_target(LethianStudioConfig
    COMMAND ${CMAKE_COMMAND} -E copy_if_different ${GAME_CONFIG} $<TARGET_FILE_DIR:LethianStudio>/game.config
    SOURCES ${GAME_CONFIG}
    VERBATIM)

add_dependencies(LethianStudio LethianStudioConfig)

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
    dear_imgui
    imguizmo)

set(LETH_PROJECT_DIR "" CACHE PATH "Project opened by the Studio when debugging")
if(LETH_PROJECT_DIR)
    set_target_properties(LethianStudio PROPERTIES
        VS_DEBUGGER_COMMAND_ARGUMENTS "--project \"${LETH_PROJECT_DIR}\"")
endif()
