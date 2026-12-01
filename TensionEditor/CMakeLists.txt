add_executable(TensionEditor
	src/EditorApplication.cpp
	src/EditorLayer.cpp
	src/EditorSession.cpp
	src/EditorCommands.cpp
	src/EditorViewport.cpp
	src/EditorConsole.cpp
	src/EditorTheme.cpp
	src/EditorInterface.cpp
	src/EditorPanels.cpp
	src/EditorWidgets.cpp
	src/GameExport.cpp
	src/Entry.cpp
	"${CMAKE_SOURCE_DIR}/Tension/src/Tension/Core/EntryPoint.cpp"
)

target_link_libraries(TensionEditor PRIVATE Tension Tension::ImGui Tension::FileDialogs)
tension_configure_cpp_target(TensionEditor)

# Development builds find the sample projects in the source tree. Packages ship them beside the editor.
target_compile_definitions(TensionEditor PRIVATE TENSION_SOURCE_SAMPLES_DIRECTORY="${CMAKE_SOURCE_DIR}/Samples")

# Double-click launch is a GUI process. The Windows subsystem still enters through main.
if(WIN32)
	set_target_properties(TensionEditor PROPERTIES WIN32_EXECUTABLE TRUE)
	if(MSVC)
		target_link_options(TensionEditor PRIVATE "/ENTRY:mainCRTStartup")
	endif()
endif()

if(TENSION_BUILD_TESTS)
	add_test(NAME TensionEditorHeadless COMMAND TensionEditor --headless --frames 1)
	add_test(NAME TensionEditorCommands
		COMMAND TensionEditor --headless --frames 1 --commands "${CMAKE_SOURCE_DIR}/Tests/Editor/create.commands")
	add_test(NAME TensionEditorRejectsUnknownEntity
		COMMAND TensionEditor --headless --frames 1 --commands "${CMAKE_SOURCE_DIR}/Tests/Editor/missing.commands")
	set_tests_properties(TensionEditorRejectsUnknownEntity PROPERTIES WILL_FAIL TRUE)

	find_package(Python3 COMPONENTS Interpreter QUIET)
	if(Python3_FOUND)
		add_test(NAME TensionEditorPackage
			COMMAND ${Python3_EXECUTABLE} "${CMAKE_SOURCE_DIR}/scripts/package_editor.py"
				--executable $<TARGET_FILE:TensionEditor>
				--runtime $<TARGET_FILE:TensionRuntime>
				--source-root "${CMAKE_SOURCE_DIR}"
				--destination "${CMAKE_BINARY_DIR}/package")
	endif()
endif()
