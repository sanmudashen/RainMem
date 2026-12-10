cmake_minimum_required(VERSION 3.25)

set(CMAKE_CXX_FLAGS_INIT "/utf-8")
project(RainMem VERSION 1.0.6 LANGUAGES CXX RC)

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

# ---------------------------------------------------------------------------
# 安装包：复用同一套 D2D / Composition 渲染，把 RainMem.exe 当 RCDATA 打进 setup 里
# ---------------------------------------------------------------------------

set(SETUP_PAYLOAD "${CMAKE_BINARY_DIR}/RainMem.exe")
set(APP_ICO "${CMAKE_SOURCE_DIR}/res/app.ico")
string(REPLACE "." "," SETUP_VER_CSV "${PROJECT_VERSION}")
set(SETUP_VER_NUM "${SETUP_VER_CSV},0")
configure_file("${CMAKE_SOURCE_DIR}/installer/setup.rc.in" "${CMAKE_BINARY_DIR}/setup_gen.rc" @ONLY)

add_executable(RainMemSetup WIN32
    ${CMAKE_SOURCE_DIR}/installer/SetupApp.cpp
    ${CMAKE_SOURCE_DIR}/src/core/Log.cpp
    ${CMAKE_SOURCE_DIR}/src/render/CompositionHost.cpp
    ${CMAKE_SOURCE_DIR}/src/render/GraphicsDevice.cpp
    ${CMAKE_BINARY_DIR}/setup_gen.rc
    ${CMAKE_SOURCE_DIR}/installer/setup.manifest
)

add_dependencies(RainMemSetup RainMem)

target_include_directories(RainMemSetup PRIVATE ${CMAKE_SOURCE_DIR}/src ${CMAKE_SOURCE_DIR}/res)

target_compile_definitions(RainMemSetup PRIVATE
    UNICODE _UNICODE NOMINMAX
    _WIN32_WINNT=0x0A00 WINVER=0x0A00 NTDDI_VERSION=0x0A00000B
    RAINMEM_SETUP_VERSION=L"${PROJECT_VERSION}")

target_compile_options(RainMemSetup PRIVATE
    /W4 /permissive- /utf-8 /bigobj /Zc:__cplusplus /EHsc /wd4100
    $<$<CONFIG:Release>:/O2 /GL /Gw /Gy>)

target_link_options(RainMemSetup PRIVATE $<$<CONFIG:Release>:/LTCG /OPT:REF /OPT:ICF>)

target_link_libraries(RainMemSetup PRIVATE
    d3d11 dxgi dxguid d2d1 dwrite dwmapi shcore shlwapi shell32
    ole32 oleaut32 uuid user32 gdi32 advapi32 windowscodecs propsys
    psapi CoreMessaging windowsapp)