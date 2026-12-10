cmake_minimum_required(VERSION 3.24)
project(RealRTS LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

option(REALRTS_BUILD_GDEXTENSION "Build the Godot GDExtension bridge (needs external/godot-cpp)" ON)

if(MSVC)
    # godot-cpp 와 같은 정적 CRT 를 사용한다
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded" CACHE STRING "")
    add_compile_options(/utf-8)
endif()

add_subdirectory(core)
add_subdirectory(tests)
add_subdirectory(tools/mapbuild)

if(REALRTS_BUILD_GDEXTENSION)
    set(GODOTCPP_API_VERSION "4.7" CACHE STRING "Godot API version for godot-cpp")
    add_subdirectory(external/godot-cpp EXCLUDE_FROM_ALL)
    add_subdirectory(gdext)
endif()
