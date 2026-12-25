set(COOK_SRC
    AssetCooker.hpp
    AssetCooker.cpp
    PakWritter.hpp
    PakWritter.cpp
    PathUtils.hpp
    Project.hpp
    Project.cpp
    TargetPlatform.hpp
    TargetPlatform.cpp
    ImageAsset.hpp
    ImageAsset.cpp
    ShaderCompiler.hpp
    ShaderCompiler.cpp
    StbImplementation.cpp)

source_group("Cook" FILES ${COOK_SRC})

add_library(leth-cook STATIC ${COOK_SRC})

target_include_directories(leth-cook
    PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${ENGINE_DIR}
    PRIVATE
    ${VENDOR_DIR}/stb)

target_link_libraries(leth-cook
    PUBLIC
    leth-core
    PRIVATE
    leth-windows
    liblz4
    nlohmann_json::nlohmann_json)

add_executable(cooker Main.cpp)

target_link_libraries(cooker
    PRIVATE
    leth-cook
    leth-windows
    nlohmann_json::nlohmann_json)
