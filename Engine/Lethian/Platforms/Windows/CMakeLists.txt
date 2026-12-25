set(WINDOWS_SRC
    WindowsApi.hpp
    Window.hpp
    Window.cpp
    WindowCallback.hpp
    WindowCallback.cpp
    Keyboard.hpp
    Keyboard.cpp
    WindowsStorage.hpp
    WindowsStorage.cpp)

source_group("Windows" FILES ${WINDOWS_SRC})

if(ENABLE_DLL)
    add_library(leth-windows
        SHARED
        ${WINDOWS_SRC})

    target_compile_definitions(leth-windows
        PUBLIC ENABLE_DLL
        PRIVATE LETH_WINDOWS_EXPORTS)
else()
    add_library(leth-windows
        STATIC
        ${WINDOWS_SRC})
endif()

target_include_directories(leth-windows
    PRIVATE
    ${ENGINE_DIR})

target_link_libraries(leth-windows
    PRIVATE
    leth-core)
