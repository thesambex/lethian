cmake_minimum_required(VERSION 4.4.5)

project(LethianStudio LANGUAGES CXX C VERSION 0.1.0)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)

if (MSVC)
    add_compile_options(/utf-8)
endif ()

set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/lib)

include(FetchContent)

FetchContent_Declare(json URL https://github.com/nlohmann/json/releases/download/v3.12.0/json.tar.xz)
FetchContent_MakeAvailable(json)

option(ENABLE_DLL "Enable Dll Build" ON)

set(VENDOR_DIR ${CMAKE_SOURCE_DIR}/Vendor)
set(ENGINE_DIR ${CMAKE_SOURCE_DIR}/Engine)

add_library(liblz4 SHARED IMPORTED GLOBAL)
set_target_properties(liblz4 PROPERTIES
    IMPORTED_IMPLIB ${VENDOR_DIR}/lz4/lib/liblz4.lib
    IMPORTED_LOCATION ${VENDOR_DIR}/lz4/lib/liblz4.dll
    INTERFACE_INCLUDE_DIRECTORIES ${VENDOR_DIR}/lz4/include)

add_subdirectory(Engine)
add_subdirectory(Studio)
add_subdirectory(Runtime)
add_subdirectory(Tools)
