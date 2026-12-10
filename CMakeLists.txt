cmake_minimum_required(VERSION 3.25)

set(CMAKE_CXX_FLAGS_INIT "/utf-8")
project(RainMem VERSION 1.0.4 LANGUAGES CXX RC)

if(NOT MSVC)
    message(FATAL_ERROR "RainMem 需要 MSVC 工具链（Visual Studio 2022 Build Tools）")
endif()

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

set(RAINMEM_SOURCES
    ${CMAKE_SOURCE_DIR}/src/main.cpp
    ${CMAKE_SOURCE_DIR}/src/app/App.cpp
    ${CMAKE_SOURCE_DIR}/src/app/Config.cpp
    ${CMAKE_SOURCE_DIR}/src/app/Theme.cpp
    ${CMAKE_SOURCE_DIR}/src/core/Log.cpp
    ${CMAKE_SOURCE_DIR}/src/mem/MemInfo.cpp
    ${CMAKE_SOURCE_DIR}/src/render/CompositionHost.cpp
    ${CMAKE_SOURCE_DIR}/src/render/GraphicsDevice.cpp
    ${CMAKE_SOURCE_DIR}/src/shell/TrayIcon.cpp
    ${CMAKE_SOURCE_DIR}/src/ui/MainWindow.cpp
  ${CMAKE_SOURCE_DIR}/src/ui/MenuWindow.cpp
)

add_executable(RainMem WIN32
    ${RAINMEM_SOURCES}
    res/app.rc
    res/app.manifest
)

target_include_directories(RainMem PRIVATE ${CMAKE_SOURCE_DIR}/src ${CMAKE_SOURCE_DIR}/res)

target_compile_definitions(RainMem PRIVATE
    UNICODE _UNICODE NOMINMAX
    _WIN32_WINNT=0x0A00 WINVER=0x0A00 NTDDI_VERSION=0x0A00000B)

target_compile_options(RainMem PRIVATE
    /W4 /permissive- /utf-8 /bigobj /Zc:__cplusplus /EHsc /wd4100
    $<$<CONFIG:Release>:/O2 /GL /Gw /Gy>)

target_link_options(RainMem PRIVATE $<$<CONFIG:Release>:/LTCG /OPT:REF /OPT:ICF>)

target_link_libraries(RainMem PRIVATE
    d3d11 dxgi dxguid d2d1 dwrite dwmapi shcore shlwapi shell32
    ole32 oleaut32 uuid user32 gdi32 advapi32 windowscodecs propsys
    psapi CoreMessaging windowsapp)