add_executable(TensionTests
	TestMain.cpp
	Core/ApplicationTests.cpp
	Core/LogTests.cpp
	Core/CommandLineTests.cpp
	Core/LayerStackTests.cpp
	Core/InputTests.cpp
	Core/GameConfigTests.cpp
	Math/MathTests.cpp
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
	Renderer/CameraTests.cpp
	Renderer/CascadedShadowsTests.cpp
	Renderer/SceneRendererTests.cpp
	Renderer/MeshLibraryTests.cpp
	Renderer/PrimitiveMeshTests.cpp
	Editor/EditorSessionTests.cpp
	Editor/EditorInterfaceTests.cpp
	Editor/EditorViewportTests.cpp
	Editor/GameExportTests.cpp
	Editor/EditorExecutableTests.cpp
	Editor/RuntimeLayerTests.cpp
	Scene/FeatureSceneTests.cpp
)

target_sources(TensionTests PRIVATE
	"${CMAKE_SOURCE_DIR}/TensionEditor/src/EditorSession.cpp"
	"${CMAKE_SOURCE_DIR}/TensionEditor/src/EditorConsole.cpp"
	"${CMAKE_SOURCE_DIR}/TensionEditor/src/EditorCommands.cpp"
	"${CMAKE_SOURCE_DIR}/TensionEditor/src/EditorViewport.cpp"
	"${CMAKE_SOURCE_DIR}/TensionEditor/src/EditorTheme.cpp"
	"${CMAKE_SOURCE_DIR}/TensionEditor/src/EditorInterface.cpp"
	"${CMAKE_SOURCE_DIR}/TensionEditor/src/EditorPanels.cpp"
	"${CMAKE_SOURCE_DIR}/TensionEditor/src/EditorWidgets.cpp"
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

target_link_libraries(TensionTests PRIVATE Tension Tension::ImGui Tension::FileDialogs doctest)
tension_configure_cpp_target(TensionTests)

add_test(NAME TensionTests COMMAND TensionTests)
