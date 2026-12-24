cmake_minimum_required(VERSION 3.20)
project(modsnigas LANGUAGES CXX C)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

enable_language(RC)

set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR})
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR})
set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/lib)

set(IMGUI_DIR ${CMAKE_SOURCE_DIR}/third_party/imgui)

# ---------------------------------------------------------------------------
# ImGui (core + Win32 + DirectX 11 backends)
# ---------------------------------------------------------------------------
add_library(imgui STATIC
    ${IMGUI_DIR}/imgui.cpp
    ${IMGUI_DIR}/imgui_draw.cpp
    ${IMGUI_DIR}/imgui_tables.cpp
    ${IMGUI_DIR}/imgui_widgets.cpp
    ${IMGUI_DIR}/backends/imgui_impl_win32.cpp
    ${IMGUI_DIR}/backends/imgui_impl_dx11.cpp
)
target_include_directories(imgui PUBLIC ${IMGUI_DIR} ${IMGUI_DIR}/backends)
target_compile_definitions(imgui PUBLIC UNICODE _UNICODE NOMINMAX WIN32_LEAN_AND_MEAN)
target_link_libraries(imgui PUBLIC d3d11 dxgi d3dcompiler dwmapi user32 gdi32)

# ---------------------------------------------------------------------------
# Injector: modsnigas.exe
# ---------------------------------------------------------------------------
add_executable(modsnigas WIN32
    src/injector/main.cpp
    src/injector/injector.rc
)
target_compile_definitions(modsnigas PRIVATE UNICODE _UNICODE NOMINMAX)
target_link_libraries(modsnigas PRIVATE user32 gdi32 kernel32)
if(MINGW)
    target_link_options(modsnigas PRIVATE -mwindows -municode -static -static-libgcc -static-libstdc++)
endif()
add_custom_command(TARGET modsnigas POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different $<TARGET_FILE:modsnigas> ${CMAKE_SOURCE_DIR}/modsnigas.exe
    COMMENT "Copy modsnigas.exe to project root"
)

# ---------------------------------------------------------------------------
# DLL: modsnigas.dll
# ---------------------------------------------------------------------------
add_library(modsnigas_dll SHARED
    src/dll/dllmain.cpp
    src/dll/overlay.cpp
    src/dll/menu.cpp
    src/dll/features.cpp
)
set_target_properties(modsnigas_dll PROPERTIES PREFIX "" OUTPUT_NAME "modsnigas" SUFFIX ".dll")
target_compile_definitions(modsnigas_dll PRIVATE UNICODE _UNICODE NOMINMAX)
target_link_libraries(modsnigas_dll PRIVATE imgui user32 gdi32 d3d11 dxgi d3dcompiler dwmapi)
if(MINGW)
    target_link_options(modsnigas_dll PRIVATE -static -static-libgcc -static-libstdc++)
endif()
add_custom_command(TARGET modsnigas_dll POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different $<TARGET_FILE:modsnigas_dll> ${CMAKE_SOURCE_DIR}/modsnigas.dll
    COMMENT "Copy modsnigas.dll to project root"
)
