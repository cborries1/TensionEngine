configure_file(
	src/Tension/Core/Version.h.in
	"${CMAKE_CURRENT_BINARY_DIR}/generated/Tension/Core/Version.h"
	@ONLY
)

add_library(Tension STATIC
	src/Tension/Core/Log.cpp
	src/Tension/Core/Assert.cpp
	src/Tension/Core/Timestep.cpp
	src/Tension/Core/CommandLine.cpp
	src/Tension/Core/Layer.cpp
	src/Tension/Core/LayerStack.cpp
	src/Tension/Core/Application.cpp
	src/Platform/GLFW/GLFWWindow.cpp
	src/Platform/Vulkan/VulkanGraphicsDevice.cpp
	src/Tension/Audio/AudioDevice.cpp
	src/Tension/Audio/Miniaudio.cpp
	src/Tension/Scripting/ScriptHost.cpp
)

add_library(Tension::Engine ALIAS Tension)

target_include_directories(Tension PUBLIC
	"${CMAKE_CURRENT_SOURCE_DIR}/src"
	"${CMAKE_CURRENT_BINARY_DIR}/generated"
)

target_compile_definitions(Tension PUBLIC GLM_FORCE_DEPTH_ZERO_TO_ONE)

target_link_libraries(Tension
	PUBLIC
		glm
	PRIVATE
		glfw
		nvrhi
		nvrhi_vk
		Vulkan::Headers
		Tension::Lua
		Tension::Miniaudio
)

# Static libraries do not absorb their private link dependencies. Executables
# that link Tension still need those libraries on the link line.
target_link_libraries(Tension INTERFACE
	$<LINK_ONLY:glfw>
	$<LINK_ONLY:nvrhi>
	$<LINK_ONLY:nvrhi_vk>
	$<LINK_ONLY:Vulkan::Headers>
	$<LINK_ONLY:Tension::Lua>
)

tension_configure_cpp_target(Tension)

set_source_files_properties(src/Tension/Audio/Miniaudio.cpp PROPERTIES
	COMPILE_OPTIONS "$<$<CXX_COMPILER_ID:GNU,Clang,AppleClang>:-w>"
)

if(MSVC)
	set_source_files_properties(src/Tension/Audio/Miniaudio.cpp PROPERTIES COMPILE_OPTIONS "/w")
endif()
