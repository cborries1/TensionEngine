add_executable(TensionTests
	TestMain.cpp
	Core/ApplicationTests.cpp
	Core/CommandLineTests.cpp
	Core/LayerStackTests.cpp
	Math/MathTests.cpp
	Platform/GraphicsDeviceTests.cpp
	Audio/AudioDeviceTests.cpp
	Scripting/ScriptHostTests.cpp
)

target_link_libraries(TensionTests PRIVATE Tension doctest)
tension_configure_cpp_target(TensionTests)

add_test(NAME TensionTests COMMAND TensionTests)
