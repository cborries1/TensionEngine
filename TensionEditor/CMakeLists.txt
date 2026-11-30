add_executable(TensionEditor
	src/EditorApplication.cpp
	src/EditorLayer.cpp
	src/EditorSession.cpp
	src/EditorCommands.cpp
	src/EditorViewport.cpp
	src/ViewportPicture.cpp
	src/GuiDrawList.cpp
	src/EditorInterface.cpp
	src/GameExport.cpp
	src/Entry.cpp
	"${CMAKE_SOURCE_DIR}/Tension/src/Tension/Core/EntryPoint.cpp"
)

target_link_libraries(TensionEditor PRIVATE Tension Tension::ImGui)
tension_configure_cpp_target(TensionEditor)

# Pixel loops for the editor image. Optimized so the editor stays responsive when the
# rest of a debug build is unoptimized.
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang|AppleClang")
	set_source_files_properties(src/GuiDrawList.cpp src/ViewportPicture.cpp
		PROPERTIES COMPILE_OPTIONS "-O2")
endif()

if(TENSION_BUILD_TESTS)
	add_test(NAME TensionEditorHeadless COMMAND TensionEditor --headless --frames 1)
	add_test(NAME TensionEditorCommands
		COMMAND TensionEditor --headless --frames 1 --commands "${CMAKE_SOURCE_DIR}/Tests/Editor/create.commands")
	add_test(NAME TensionEditorRejectsUnknownEntity
		COMMAND TensionEditor --headless --frames 1 --commands "${CMAKE_SOURCE_DIR}/Tests/Editor/missing.commands")
	set_tests_properties(TensionEditorRejectsUnknownEntity PROPERTIES WILL_FAIL TRUE)
endif()
