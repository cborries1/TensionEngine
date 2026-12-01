add_executable(TensionRuntime
	src/RuntimeApplication.cpp
	src/RuntimeLayer.cpp
	src/Entry.cpp
	"${CMAKE_SOURCE_DIR}/Tension/src/Tension/Core/EntryPoint.cpp"
)

target_link_libraries(TensionRuntime PRIVATE Tension)
tension_configure_cpp_target(TensionRuntime)

# A game opens its own window. On Windows it starts without a console.
if(WIN32)
	set_target_properties(TensionRuntime PROPERTIES WIN32_EXECUTABLE TRUE)
	if(MSVC)
		target_link_options(TensionRuntime PRIVATE "/ENTRY:mainCRTStartup")
	endif()
endif()

if(TENSION_BUILD_TESTS)
	add_test(NAME TensionRuntimeHeadless COMMAND TensionRuntime --headless --frames 1)
	add_test(NAME TensionRuntimePlaysScene
		COMMAND TensionRuntime --headless --frames 2 --scene "${CMAKE_SOURCE_DIR}/Tests/Editor/play.tscene")
	add_test(NAME TensionRuntimeRejectsBadScene
		COMMAND TensionRuntime --headless --frames 1 --scene "${CMAKE_SOURCE_DIR}/Tests/Editor/broken.tscene")
	set_tests_properties(TensionRuntimeRejectsBadScene PROPERTIES WILL_FAIL TRUE)
endif()
