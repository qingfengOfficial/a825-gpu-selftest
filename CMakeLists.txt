cmake_minimum_required(VERSION 3.20)
project(A825GpuSelfTest LANGUAGES CXX)
enable_language(RC)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

add_executable(A825GpuSelfTest WIN32 src/main.cpp app.rc)

target_include_directories(A825GpuSelfTest PRIVATE src ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_definitions(A825GpuSelfTest PRIVATE UNICODE _UNICODE NOMINMAX WIN32_LEAN_AND_MEAN)

if(MSVC)
    target_compile_options(A825GpuSelfTest PRIVATE /W3 /utf-8 /EHsc)
    target_link_options(A825GpuSelfTest PRIVATE /SUBSYSTEM:WINDOWS)
endif()

target_link_libraries(A825GpuSelfTest PRIVATE d3d11 dxgi user32 gdi32 gdiplus shell32)
