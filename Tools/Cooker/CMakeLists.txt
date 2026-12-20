set(COOKER_SRC
    Main.cpp
    PakWritter.hpp
    PakWritter.cpp)

source_group("Cooker" FILES ${COOKER_SRC})

add_executable(cooker ${COOKER_SRC})

target_include_directories(cooker
    PRIVATE
    ${VENDOR_DIR}/lz4/include
	${ENGINE_DIR})

target_link_directories(cooker
    PRIVATE
    ${VENDOR_DIR}/lz4/lib)

target_link_libraries(cooker
    PRIVATE
	leth-core
    liblz4
    nlohmann_json::nlohmann_json)
