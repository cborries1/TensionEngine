add_executable(TensionTests
	TestMain.cpp
	Core/ApplicationTests.cpp
	Core/LogTests.cpp
	Core/FaultGuardTests.cpp
	Core/CommandLineTests.cpp
	Core/LayerStackTests.cpp
	Math/MathTests.cpp
	Platform/GraphicsDeviceTests.cpp
	Audio/AudioDeviceTests.cpp
	Audio/SoundTests.cpp
	Scripting/ScriptHostTests.cpp
	Physics/PhysicsWorldTests.cpp
	Scene/SceneTests.cpp
	Scene/SceneHierarchyTests.cpp
	Scene/SceneDocumentTests.cpp
	Scene/SceneViewTests.cpp
	Scripting/SceneScriptTests.cpp
	Renderer/TextureTests.cpp
	Renderer/GltfImporterTests.cpp
	Renderer/PbrBrdfTests.cpp
	Renderer/ImageBasedLightTests.cpp
	Renderer/ShadowMapTests.cpp
	Renderer/SsaoTests.cpp
	Renderer/HdrPipelineTests.cpp
	Renderer/MeshGizmoTests.cpp
	Renderer/CameraTests.cpp
	Renderer/MeshLibraryTests.cpp
	Renderer/PrimitiveMeshTests.cpp
	Renderer/RendererTests.cpp
	Editor/EditorSessionTests.cpp
	Editor/EditorInterfaceTests.cpp
	Editor/EditorExecutableTests.cpp
	Editor/RuntimeLayerTests.cpp
	Scene/FeatureSceneTests.cpp
)

target_sources(TensionTests PRIVATE
	"${CMAKE_SOURCE_DIR}/TensionEditor/src/EditorSession.cpp"
	"${CMAKE_SOURCE_DIR}/TensionEditor/src/EditorConsole.cpp"
	"${CMAKE_SOURCE_DIR}/TensionEditor/src/EditorCommands.cpp"
	"${CMAKE_SOURCE_DIR}/TensionEditor/src/EditorViewport.cpp"
	"${CMAKE_SOURCE_DIR}/TensionEditor/src/ViewportPicture.cpp"
	"${CMAKE_SOURCE_DIR}/TensionEditor/src/GuiDrawList.cpp"
	"${CMAKE_SOURCE_DIR}/TensionEditor/src/EditorInterface.cpp"
	"${CMAKE_SOURCE_DIR}/TensionEditor/src/GameExport.cpp"
	"${CMAKE_SOURCE_DIR}/TensionEditor/src/EditorLayer.cpp"
	"${CMAKE_SOURCE_DIR}/TensionRuntime/src/RuntimeLayer.cpp"
)

target_include_directories(TensionTests PRIVATE
	"${CMAKE_SOURCE_DIR}/TensionEditor/src"
	"${CMAKE_SOURCE_DIR}/TensionRuntime/src"
	"${CMAKE_CURRENT_BINARY_DIR}"
)

string(REPLACE "\\" "/" TENSION_FEATURE_TEST_DIRECTORY "${CMAKE_SOURCE_DIR}/Content/FeatureTest")

file(GENERATE OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/TensionTestPaths.h" CONTENT
"#pragma once
#define TENSION_EDITOR_EXECUTABLE \"$<TARGET_FILE:TensionEditor>\"
#define TENSION_RUNTIME_EXECUTABLE \"$<TARGET_FILE:TensionRuntime>\"
#define TENSION_FEATURE_TEST_DIRECTORY \"${TENSION_FEATURE_TEST_DIRECTORY}\"
")

add_dependencies(TensionTests TensionEditor TensionRuntime)

target_link_libraries(TensionTests PRIVATE Tension Tension::ImGui doctest)
tension_configure_cpp_target(TensionTests)

add_test(NAME TensionTests COMMAND TensionTests)
