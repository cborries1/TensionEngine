configure_file(
	src/Tension/Core/Version.h.in
	"${CMAKE_CURRENT_BINARY_DIR}/generated/Tension/Core/Version.h"
	@ONLY
)

add_library(Tension STATIC
	src/Tension/Core/Log.cpp
	src/Tension/Core/Assert.cpp
	src/Tension/Core/FaultGuard.cpp
	src/Tension/Core/Timestep.cpp
	src/Tension/Core/CommandLine.cpp
	src/Tension/Core/QuotedText.cpp
	src/Tension/Core/Layer.cpp
	src/Tension/Core/LayerStack.cpp
	src/Tension/Core/Application.cpp
	src/Platform/GLFW/GLFWWindow.cpp
	src/Platform/Vulkan/VulkanGraphicsDevice.cpp
	src/Platform/Vulkan/VulkanShaderCompiler.cpp
	src/Platform/Vulkan/VulkanPbrRenderer.cpp
	src/Tension/Audio/AudioDevice.cpp
	src/Tension/Audio/SoundLibrary.cpp
	src/Tension/Audio/Miniaudio.cpp
	src/Tension/Scripting/ScriptHost.cpp
	src/Tension/Physics/PhysicsWorld.cpp
	src/Tension/Scene/Scene.cpp
	src/Tension/Scene/SceneView.cpp
	src/Tension/Renderer/ScenePicture.cpp
	src/Tension/Scene/SceneScript.cpp
	src/Tension/Scene/SceneDocument.cpp
	src/Tension/Renderer/Image.cpp
	src/Tension/Renderer/ImageDecoder.cpp
	src/Tension/Renderer/StbImage.cpp
	src/Tension/Renderer/Texture.cpp
	src/Tension/Renderer/Mesh.cpp
	src/Tension/Renderer/PrimitiveMesh.cpp
	src/Tension/Renderer/Cgltf.cpp
	src/Tension/Renderer/GltfImporter.cpp
	src/Tension/Renderer/Sampling.cpp
	src/Tension/Renderer/PbrBrdf.cpp
	src/Tension/Renderer/ImageBasedLight.cpp
	src/Tension/Renderer/EnvironmentLibrary.cpp
	src/Tension/Renderer/Camera.cpp
	src/Tension/Renderer/ShadowMap.cpp
	src/Tension/Renderer/Ssao.cpp
	src/Tension/Renderer/HdrPipeline.cpp
	src/Tension/Renderer/MeshGizmo.cpp
	src/Tension/Renderer/MeshLibrary.cpp
	src/Tension/Renderer/Renderer.cpp
)

add_library(Tension::Engine ALIAS Tension)

target_include_directories(Tension PUBLIC
	"${CMAKE_CURRENT_SOURCE_DIR}/src"
	"${CMAKE_CURRENT_BINARY_DIR}/generated"
)

target_include_directories(Tension PRIVATE
	"${cgltf_SOURCE_DIR}"
	"${stb_SOURCE_DIR}"
)

target_compile_definitions(Tension PUBLIC GLM_FORCE_DEPTH_ZERO_TO_ONE)

if(WIN32 OR APPLE)
	find_package(Vulkan REQUIRED)
	set(TENSION_VULKAN_LOADER Vulkan::Vulkan)
else()
	find_library(TENSION_VULKAN_LOADER NAMES vulkan
		PATHS /usr/lib/x86_64-linux-gnu /lib/x86_64-linux-gnu)
	if(NOT TENSION_VULKAN_LOADER AND EXISTS "/usr/lib/x86_64-linux-gnu/libvulkan.so.1")
		set(TENSION_VULKAN_LOADER "/usr/lib/x86_64-linux-gnu/libvulkan.so.1")
	endif()
	if(NOT TENSION_VULKAN_LOADER)
		message(FATAL_ERROR "Vulkan loader not found")
	endif()
endif()

set(TENSION_GLSLANG_LIBS "")
if(TARGET glslang::glslang)
	list(APPEND TENSION_GLSLANG_LIBS glslang::glslang)
endif()
if(TARGET glslang::SPIRV)
	list(APPEND TENSION_GLSLANG_LIBS glslang::SPIRV)
endif()
if(TARGET glslang::glslang-default-resource-limits)
	list(APPEND TENSION_GLSLANG_LIBS glslang::glslang-default-resource-limits)
endif()
if(NOT TENSION_GLSLANG_LIBS)
	set(TENSION_GLSLANG_LIBS glslang SPIRV glslang-default-resource-limits)
endif()

if(UNIX AND NOT APPLE)
	find_package(X11 REQUIRED)
endif()

target_link_libraries(Tension
	PUBLIC
		glm
	PRIVATE
		glfw
		nvrhi_vk
		nvrhi
		Vulkan::Headers
		${TENSION_VULKAN_LOADER}
		${TENSION_GLSLANG_LIBS}
		Tension::Lua
		Tension::Miniaudio
		reactphysics3d
)

if(UNIX AND NOT APPLE)
	target_link_libraries(Tension PRIVATE X11::X11)
	target_link_libraries(Tension INTERFACE $<LINK_ONLY:X11::X11>)
elseif(APPLE)
	target_sources(Tension PRIVATE src/Platform/GLFW/CocoaPresent.mm)
	target_link_libraries(Tension PRIVATE "-framework Cocoa")
endif()

# Static libraries do not absorb their private link dependencies. Executables
# that link Tension still need those libraries on the link line.
target_link_libraries(Tension INTERFACE
	$<LINK_ONLY:glfw>
	$<LINK_ONLY:nvrhi_vk>
	$<LINK_ONLY:nvrhi>
	$<LINK_ONLY:Vulkan::Headers>
	$<LINK_ONLY:${TENSION_VULKAN_LOADER}>
	$<LINK_ONLY:Tension::Lua>
	$<LINK_ONLY:reactphysics3d>
)

foreach(tension_glslang IN LISTS TENSION_GLSLANG_LIBS)
	target_link_libraries(Tension INTERFACE $<LINK_ONLY:${tension_glslang}>)
endforeach()

tension_configure_cpp_target(Tension)

set_source_files_properties(src/Tension/Audio/Miniaudio.cpp PROPERTIES
	COMPILE_OPTIONS "$<$<CXX_COMPILER_ID:GNU,Clang,AppleClang>:-w>"
)
set_source_files_properties(src/Tension/Renderer/Cgltf.cpp src/Tension/Renderer/StbImage.cpp PROPERTIES
	COMPILE_OPTIONS "$<$<CXX_COMPILER_ID:GNU,Clang,AppleClang>:-w>"
)

if(MSVC)
	set_source_files_properties(src/Tension/Audio/Miniaudio.cpp src/Tension/Renderer/Cgltf.cpp src/Tension/Renderer/StbImage.cpp
		PROPERTIES COMPILE_OPTIONS "/w")
endif()
