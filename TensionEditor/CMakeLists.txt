add_executable(TensionEditor
	src/EditorApplication.cpp
	src/EditorLayer.cpp
	src/Entry.cpp
	"${CMAKE_SOURCE_DIR}/Tension/src/Tension/Core/EntryPoint.cpp"
)

target_link_libraries(TensionEditor PRIVATE Tension)
tension_configure_cpp_target(TensionEditor)

if(TENSION_BUILD_TESTS)
	add_test(NAME TensionEditorHeadless COMMAND TensionEditor --headless --frames 1)
endif()
