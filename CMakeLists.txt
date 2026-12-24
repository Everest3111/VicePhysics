cmake_minimum_required(VERSION 3.21)
project(VicePhysics CXX)

if(NOT CMAKE_SIZEOF_VOID_P EQUAL 8)
  message(FATAL_ERROR "ViceHook plugins are x64 only")
endif()

# The SDK folder of ViceHook 0.29.2: template/SDK in its source, with inc/ and lib/ViceHook.lib.
set(VICEHOOK_SDK "" CACHE PATH "ViceHook SDK folder (inc/ and lib/)")
if(NOT EXISTS "${VICEHOOK_SDK}/inc/main.h")
  message(FATAL_ERROR "Set VICEHOOK_SDK to the ViceHook SDK folder: cmake -DVICEHOOK_SDK=... (see README.md)")
endif()

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")  # no VC++ redist needed

add_library(VicePhysics SHARED src/main.cpp)
set_target_properties(VicePhysics PROPERTIES SUFFIX ".asi")
target_include_directories(VicePhysics PRIVATE "${VICEHOOK_SDK}/inc")
target_link_libraries(VicePhysics PRIVATE "${VICEHOOK_SDK}/lib/ViceHook.lib")
target_compile_definitions(VicePhysics PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
# threadSafeInit-: no guarded statics, the game's thread storage is moved
target_compile_options(VicePhysics PRIVATE /W4 /utf-8 /Zc:threadSafeInit-)
