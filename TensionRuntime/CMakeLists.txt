add_executable(TensionRuntime
	src/RuntimeApplication.cpp
	src/Entry.cpp
	"${CMAKE_SOURCE_DIR}/Tension/src/Tension/Core/EntryPoint.cpp"
)

target_link_libraries(TensionRuntime PRIVATE Tension)
tension_configure_cpp_target(TensionRuntime)

if(TENSION_BUILD_TESTS)
	add_test(NAME TensionRuntimeHeadless COMMAND TensionRuntime --headless --frames 1)
endif()
