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
	src/Tension/Core/QuotedText.cpp
	src/Tension/Core/Input.cpp
	src/Tension/Core/GameConfig.cpp
	src/Tension/Core/Layer.cpp
	src/Tension/Core/LayerStack.cpp
	src/Tension/Core/Application.cpp
	src/Platform/GLFW/GLFWWindow.cpp
	src/Platform/Vulkan/VulkanContext.cpp
	src/Tension/Audio/AudioDevice.cpp
	src/Tension/Audio/SoundLibrary.cpp
	src/Tension/Audio/Miniaudio.cpp
	src/Tension/Scripting/ScriptHost.cpp
	src/Tension/Physics/PhysicsWorld.cpp
	src/Tension/Scene/Scene.cpp
	src/Tension/Scene/SceneScript.cpp
	src/Tension/Scene/SceneDocument.cpp
	src/Tension/Scene/SceneView.cpp
	src/Tension/Renderer/Image.cpp
	src/Tension/Renderer/ImageDecoder.cpp
	src/Tension/Renderer/StbImage.cpp
	src/Tension/Renderer/Texture.cpp
	src/Tension/Renderer/TextureLibrary.cpp
	src/Tension/Renderer/Mesh.cpp
	src/Tension/Renderer/PrimitiveMesh.cpp
	src/Tension/Renderer/Cgltf.cpp
	src/Tension/Renderer/GltfImporter.cpp
	src/Tension/Renderer/Camera.cpp
	src/Tension/Renderer/CascadedShadows.cpp
	src/Tension/Renderer/MeshLibrary.cpp
	src/Tension/Renderer/EnvironmentLibrary.cpp
	src/Tension/Renderer/SceneRenderer.cpp
	src/Tension/Renderer/EnvironmentBaker.cpp
	src/Tension/Renderer/Readback.cpp
	src/Tension/ImGui/ImGuiRenderer.cpp
	src/Tension/ImGui/ImGuiLayer.cpp
	src/Tension/ImGui/GameUi.cpp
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

# Vulkan is loaded at run time through vulkan.hpp's dynamic dispatcher, so building needs no
# Vulkan SDK and the executables start (and report an error) on machines without a driver.
target_compile_definitions(Tension PUBLIC
	GLM_FORCE_DEPTH_ZERO_TO_ONE
	GLM_ENABLE_EXPERIMENTAL
	VK_NO_PROTOTYPES
)

if(UNIX AND NOT APPLE)
	find_package(X11 REQUIRED)
endif()

# NVRHI is part of the renderer's public interface: SceneRenderer and the ImGui backend
# hand textures and command lists to their callers.
target_link_libraries(Tension
	PUBLIC
		glm
		nvrhi
		nvrhi_vk
		Vulkan::Headers
		Tension::ImGui
	PRIVATE
		glfw
		Tension::Lua
		Tension::Miniaudio
		reactphysics3d
)

if(UNIX AND NOT APPLE)
	target_link_libraries(Tension PRIVATE X11::X11 ${CMAKE_DL_LIBS})
	target_link_libraries(Tension INTERFACE $<LINK_ONLY:X11::X11> ${CMAKE_DL_LIBS})
endif()

# Static libraries do not absorb their private link dependencies. Executables that link
# Tension still need those libraries on the link line.
target_link_libraries(Tension INTERFACE
	$<LINK_ONLY:glfw>
	$<LINK_ONLY:Tension::Lua>
	$<LINK_ONLY:reactphysics3d>
)

tension_configure_cpp_target(Tension)

tension_add_shaders(Tension "${CMAKE_CURRENT_SOURCE_DIR}/shaders"
	mesh.vert
	shadow.vert
	shadow.frag
	prepass.frag
	forward.frag
	mask.frag
	fullscreen.vert
	ssao.frag
	blur.frag
	sky.vert
	sky.frag
	bloom_down.frag
	bloom_up.frag
	tonemap.frag
	fxaa.frag
	grid.frag
	outline.frag
	imgui.vert
	imgui.frag
	sky.comp
	equirect.comp
	downsample.comp
	irradiance.comp
	prefilter.comp
	brdf.comp
)

tension_embed_file(Tension Font_Roboto "${TENSION_IMGUI_FONT_DIRECTORY}/Roboto-Medium.ttf")
tension_embed_file(Tension Font_Cousine "${TENSION_IMGUI_FONT_DIRECTORY}/Cousine-Regular.ttf")

set(tension_third_party_units
	src/Tension/Audio/Miniaudio.cpp
	src/Tension/Renderer/Cgltf.cpp
	src/Tension/Renderer/StbImage.cpp
)
if(MSVC)
	set_source_files_properties(${tension_third_party_units} PROPERTIES COMPILE_OPTIONS "/w")
else()
	set_source_files_properties(${tension_third_party_units} PROPERTIES COMPILE_OPTIONS "-w")
endif()
