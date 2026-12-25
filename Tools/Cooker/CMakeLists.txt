set(COOK_SRC
    AssetCooker.hpp
    AssetCooker.cpp
    PakWritter.hpp
    PakWritter.cpp)

source_group("Cook" FILES ${COOK_SRC})

add_library(leth-cook STATIC ${COOK_SRC})

target_include_directories(leth-cook
    PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${ENGINE_DIR})

target_link_libraries(leth-cook
    PUBLIC
    leth-core
    PRIVATE
    liblz4)

add_executable(cooker Main.cpp)

target_link_libraries(cooker
    PRIVATE
    leth-cook
    leth-windows
    nlohmann_json::nlohmann_json)
