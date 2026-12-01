cmake_minimum_required(VERSION 3.24)

project(Tension
	VERSION 0.1.0
	DESCRIPTION "Tension 3D game engine"
	LANGUAGES C CXX
)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
	set(CMAKE_BUILD_TYPE Debug CACHE STRING "Build type" FORCE)
endif()

option(TENSION_BUILD_TESTS "Build Tension unit tests and headless host smokes" ON)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# Distributed builds link the static Visual C++ runtime. The editor folder then
# starts on a Windows install that does not have the Visual C++ redistributable.
if(MSVC)
	set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()

# windows.h defines min and max as macros. Engine code uses std::min and glm.
if(WIN32)
	add_compile_definitions(NOMINMAX)
endif()

# Every executable lands in one folder, so the editor finds TensionRuntime beside itself for export.
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")

list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/cmake")

include(TensionWarnings)
include(TensionEmbed)
include(Dependencies)

if(TENSION_BUILD_TESTS)
	enable_testing()
endif()

add_subdirectory(Tension)
add_subdirectory(TensionEditor)
add_subdirectory(TensionRuntime)

if(TENSION_BUILD_TESTS)
	add_subdirectory(Tests)
endif()
