add_executable(TensionEditor
	src/EditorApplication.cpp
	src/EditorLayer.cpp
	src/EditorSession.cpp
	src/EditorCommands.cpp
	src/EditorViewport.cpp
	src/GameExport.cpp
	src/Entry.cpp
	"${CMAKE_SOURCE_DIR}/Tension/src/Tension/Core/EntryPoint.cpp"
)

target_link_libraries(TensionEditor PRIVATE Tension)
tension_configure_cpp_target(TensionEditor)

if(TENSION_BUILD_TESTS)
	add_test(NAME TensionEditorHeadless COMMAND TensionEditor --headless --frames 1)
	add_test(NAME TensionEditorCommands
		COMMAND TensionEditor --headless --frames 1 --commands "${CMAKE_SOURCE_DIR}/Tests/Editor/create.commands")
	add_test(NAME TensionEditorRejectsUnknownEntity
		COMMAND TensionEditor --headless --frames 1 --commands "${CMAKE_SOURCE_DIR}/Tests/Editor/missing.commands")
	set_tests_properties(TensionEditorRejectsUnknownEntity PROPERTIES WILL_FAIL TRUE)
endif()
