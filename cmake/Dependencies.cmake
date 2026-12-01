include(FetchContent)

# Pins are tags where the project publishes them.
# NVRHI commit 648f745142a929a1a61c91799a3be1f6969bbcf8 is main as of 2026-11-12.
# ImGuizmo commit 5b473bc30438dc128520b90b688745bca85c4a91 is master as of 2026-11-24.
# portable-file-dialogs commit c12ea8c9a727f5320a2b4570aee863bbede2a204 is main as of 2025-03-21.

set(GLFW_BUILD_DOCS OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(GLFW_INSTALL OFF CACHE BOOL "" FORCE)
set(USE_MSVC_RUNTIME_LIBRARY_DLL OFF CACHE BOOL "" FORCE)

FetchContent_Declare(
	glfw
	GIT_REPOSITORY https://github.com/glfw/glfw.git
	GIT_TAG 3.5.1
	GIT_SHALLOW TRUE
)

set(GLM_BUILD_LIBRARY OFF CACHE BOOL "" FORCE)
set(GLM_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(GLM_BUILD_INSTALL OFF CACHE BOOL "" FORCE)

FetchContent_Declare(
	glm
	GIT_REPOSITORY https://github.com/g-truc/glm.git
	GIT_TAG 1.0.3
	GIT_SHALLOW TRUE
)

set(NVRHI_BUILD_SHARED OFF CACHE BOOL "" FORCE)
set(NVRHI_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(NVRHI_INSTALL OFF CACHE BOOL "" FORCE)
set(NVRHI_WITH_VULKAN ON CACHE BOOL "" FORCE)
set(NVRHI_WITH_VALIDATION ON CACHE BOOL "" FORCE)
set(NVRHI_WITH_DX12 OFF CACHE BOOL "" FORCE)
set(NVRHI_WITH_RTXMU OFF CACHE BOOL "" FORCE)
set(NVRHI_WITH_AFTERMATH OFF CACHE BOOL "" FORCE)
set(NVRHI_WITH_NVAPI OFF CACHE BOOL "" FORCE)

FetchContent_Declare(
	nvrhi
	GIT_REPOSITORY https://github.com/NVIDIA-RTX/NVRHI.git
	GIT_TAG 648f745142a929a1a61c91799a3be1f6969bbcf8
)

# miniaudio ships a CMake project for its examples. Point SOURCE_SUBDIR at a
# directory that does not exist so FetchContent downloads the header without
# adding that project. The engine compiles miniaudio.h in one translation unit.
FetchContent_Declare(
	miniaudio
	GIT_REPOSITORY https://github.com/mackron/miniaudio.git
	GIT_TAG 0.11.26
	GIT_SHALLOW TRUE
	SOURCE_SUBDIR do-not-add
)

FetchContent_Declare(
	lua
	GIT_REPOSITORY https://github.com/lua/lua.git
	GIT_TAG v5.5.1
	GIT_SHALLOW TRUE
)

set(DOCTEST_WITH_TESTS OFF CACHE BOOL "" FORCE)
set(DOCTEST_NO_INSTALL ON CACHE BOOL "" FORCE)

FetchContent_Declare(
	doctest
	GIT_REPOSITORY https://github.com/doctest/doctest.git
	GIT_TAG v2.4.12
	GIT_SHALLOW TRUE
)

# cgltf and stb are single-header libraries. SOURCE_SUBDIR points at a directory
# that does not exist so FetchContent downloads them without adding a project.
FetchContent_Declare(
	cgltf
	GIT_REPOSITORY https://github.com/jkuhlmann/cgltf.git
	GIT_TAG v1.15
	GIT_SHALLOW TRUE
	SOURCE_SUBDIR do-not-add
)

FetchContent_Declare(
	stb
	GIT_REPOSITORY https://github.com/nothings/stb.git
	GIT_TAG 6b5799bae8a1fe3792691ef4b72ae26434c3e799
	GIT_SHALLOW FALSE
	SOURCE_SUBDIR do-not-add
)

set(GLSLANG_TESTS OFF CACHE BOOL "" FORCE)
set(GLSLANG_ENABLE_INSTALL OFF CACHE BOOL "" FORCE)
# The glslang standalone compiler turns engine GLSL into SPIR-V at build time.
set(ENABLE_GLSLANG_BINARIES ON CACHE BOOL "" FORCE)
set(ENABLE_SPVREMAPPER OFF CACHE BOOL "" FORCE)
set(ENABLE_OPT OFF CACHE BOOL "" FORCE)
set(ENABLE_HLSL OFF CACHE BOOL "" FORCE)
set(ENABLE_CTEST OFF CACHE BOOL "" FORCE)
set(BUILD_EXTERNAL OFF CACHE BOOL "" FORCE)
set(ENABLE_GLSLANG_JS OFF CACHE BOOL "" FORCE)

FetchContent_Declare(
	glslang
	GIT_REPOSITORY https://github.com/KhronosGroup/glslang.git
	GIT_TAG vulkan-sdk-1.4.363.0
	GIT_SHALLOW TRUE
)

set(RP3D_COMPILE_TESTBED OFF CACHE BOOL "" FORCE)
set(RP3D_COMPILE_TESTS OFF CACHE BOOL "" FORCE)
set(RP3D_PROFILING_ENABLED OFF CACHE BOOL "" FORCE)
set(RP3D_CODE_COVERAGE_ENABLED OFF CACHE BOOL "" FORCE)
set(RP3D_DOUBLE_PRECISION_ENABLED OFF CACHE BOOL "" FORCE)
set(RP3D_GENERATE_DOCUMENTATION OFF CACHE BOOL "" FORCE)

FetchContent_Declare(
	reactphysics3d
	GIT_REPOSITORY https://github.com/DanielChappuis/reactphysics3d.git
	GIT_TAG v0.10.2
	GIT_SHALLOW TRUE
)

# Dear ImGui draws the editor and in-game text. SOURCE_SUBDIR skips its examples.
FetchContent_Declare(
	imgui
	GIT_REPOSITORY https://github.com/ocornut/imgui.git
	GIT_TAG v1.93.1-docking
	GIT_SHALLOW TRUE
	SOURCE_SUBDIR do-not-add
)

FetchContent_Declare(
	imguizmo
	GIT_REPOSITORY https://github.com/CedricGuillemet/ImGuizmo.git
	GIT_TAG 5b473bc30438dc128520b90b688745bca85c4a91
	SOURCE_SUBDIR do-not-add
)

# Native open and save dialogs for the editor. Header only.
FetchContent_Declare(
	portable_file_dialogs
	GIT_REPOSITORY https://github.com/samhocevar/portable-file-dialogs.git
	GIT_TAG c12ea8c9a727f5320a2b4570aee863bbede2a204
	SOURCE_SUBDIR do-not-add
)

FetchContent_MakeAvailable(glfw glm nvrhi miniaudio lua cgltf stb glslang reactphysics3d imgui imguizmo
	portable_file_dialogs)

# DefaultLogger calls std::chrono::system_clock and includes <ctime> only.
# MSVC declares that clock from <chrono>, not from <ctime> or <mutex>.
if(MSVC)
	set(tension_default_logger "${reactphysics3d_SOURCE_DIR}/include/reactphysics3d/utils/DefaultLogger.h")
	file(READ "${tension_default_logger}" tension_default_logger_text)
	string(FIND "${tension_default_logger_text}" "#include <chrono>" tension_chrono_include)
	if(tension_chrono_include EQUAL -1)
		string(REPLACE "#include <ctime>" "#include <ctime>\n#include <chrono>"
			tension_default_logger_text "${tension_default_logger_text}")
		file(WRITE "${tension_default_logger}" "${tension_default_logger_text}")
	endif()
endif()

if(TENSION_BUILD_TESTS)
	FetchContent_MakeAvailable(doctest)
endif()

set(TENSION_LUA_SOURCES
	lapi.c
	lauxlib.c
	lbaselib.c
	lcode.c
	lcorolib.c
	lctype.c
	ldblib.c
	ldebug.c
	ldo.c
	ldump.c
	lfunc.c
	lgc.c
	linit.c
	liolib.c
	llex.c
	lmathlib.c
	lmem.c
	loadlib.c
	lobject.c
	lopcodes.c
	loslib.c
	lparser.c
	lstate.c
	lstring.c
	lstrlib.c
	ltable.c
	ltablib.c
	ltm.c
	lundump.c
	lutf8lib.c
	lvm.c
	lzio.c
)

set(tension_lua_files "")
foreach(tension_lua_source IN LISTS TENSION_LUA_SOURCES)
	set(tension_lua_file "${lua_SOURCE_DIR}/${tension_lua_source}")
	if(NOT EXISTS "${tension_lua_file}")
		message(FATAL_ERROR "Pinned Lua sources are missing ${tension_lua_file}")
	endif()
	list(APPEND tension_lua_files "${tension_lua_file}")
endforeach()

add_library(TensionLua STATIC ${tension_lua_files})
add_library(Tension::Lua ALIAS TensionLua)
target_include_directories(TensionLua PUBLIC "${lua_SOURCE_DIR}")

if(UNIX AND NOT APPLE)
	target_compile_definitions(TensionLua PRIVATE LUA_USE_LINUX)
	target_link_libraries(TensionLua PUBLIC m dl)
elseif(APPLE)
	target_compile_definitions(TensionLua PRIVATE LUA_USE_MACOSX)
	target_link_libraries(TensionLua PUBLIC m)
endif()

target_compile_options(TensionLua PRIVATE
	$<$<C_COMPILER_ID:GNU,Clang,AppleClang>:-w>
)
set_target_properties(TensionLua PROPERTIES
	C_STANDARD 99
	C_STANDARD_REQUIRED ON
	C_EXTENSIONS OFF
)

if(NOT EXISTS "${miniaudio_SOURCE_DIR}/miniaudio.h")
	message(FATAL_ERROR "Pinned miniaudio sources are missing miniaudio.h")
endif()

add_library(TensionMiniaudio INTERFACE)
add_library(Tension::Miniaudio ALIAS TensionMiniaudio)
target_include_directories(TensionMiniaudio INTERFACE "${miniaudio_SOURCE_DIR}")

if(NOT EXISTS "${imgui_SOURCE_DIR}/imgui.cpp")
	message(FATAL_ERROR "Pinned Dear ImGui sources are missing imgui.cpp")
endif()

# Dear ImGui, its GLFW platform backend, and ImGuizmo. The engine supplies the NVRHI renderer backend.
add_library(TensionImGui STATIC
	"${imgui_SOURCE_DIR}/imgui.cpp"
	"${imgui_SOURCE_DIR}/imgui_draw.cpp"
	"${imgui_SOURCE_DIR}/imgui_tables.cpp"
	"${imgui_SOURCE_DIR}/imgui_widgets.cpp"
	"${imgui_SOURCE_DIR}/misc/cpp/imgui_stdlib.cpp"
	"${imgui_SOURCE_DIR}/backends/imgui_impl_glfw.cpp"
	"${imguizmo_SOURCE_DIR}/src/ImGuizmo.cpp"
)
add_library(Tension::ImGui ALIAS TensionImGui)
target_include_directories(TensionImGui PUBLIC
	"${imgui_SOURCE_DIR}"
	"${imgui_SOURCE_DIR}/backends"
	"${imgui_SOURCE_DIR}/misc/cpp"
	"${imguizmo_SOURCE_DIR}/src"
)
target_compile_definitions(TensionImGui PUBLIC IMGUI_DEFINE_MATH_OPERATORS IMGUI_DISABLE_OBSOLETE_FUNCTIONS)
target_link_libraries(TensionImGui PUBLIC glfw)
target_compile_options(TensionImGui PRIVATE
	$<$<CXX_COMPILER_ID:GNU,Clang,AppleClang>:-w>
)
if(MSVC)
	target_compile_options(TensionImGui PRIVATE /w)
endif()

add_library(TensionFileDialogs INTERFACE)
add_library(Tension::FileDialogs ALIAS TensionFileDialogs)
target_include_directories(TensionFileDialogs SYSTEM INTERFACE "${portable_file_dialogs_SOURCE_DIR}")

# Fonts shipped with Dear ImGui (Apache 2.0 and SIL OFL), embedded in the editor binary.
set(TENSION_IMGUI_FONT_DIRECTORY "${imgui_SOURCE_DIR}/misc/fonts" CACHE INTERNAL "")
