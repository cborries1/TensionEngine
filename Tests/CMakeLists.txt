add_executable(TensionTests
	TestMain.cpp
	Core/ApplicationTests.cpp
	Core/CommandLineTests.cpp
	Core/LayerStackTests.cpp
	Math/MathTests.cpp
	Platform/GraphicsDeviceTests.cpp
	Audio/AudioDeviceTests.cpp
	Scripting/ScriptHostTests.cpp
	Physics/PhysicsWorldTests.cpp
	Scene/SceneTests.cpp
	Scripting/SceneScriptTests.cpp
	Renderer/TextureTests.cpp
	Renderer/GltfImporterTests.cpp
	Renderer/PbrBrdfTests.cpp
	Renderer/ImageBasedLightTests.cpp
	Renderer/ShadowMapTests.cpp
	Renderer/SsaoTests.cpp
	Renderer/HdrPipelineTests.cpp
	Renderer/MeshGizmoTests.cpp
	Renderer/RendererTests.cpp
)

target_link_libraries(TensionTests PRIVATE Tension doctest)
tension_configure_cpp_target(TensionTests)

add_test(NAME TensionTests COMMAND TensionTests)
