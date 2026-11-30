function(tension_configure_cpp_target target)
	target_compile_features(${target} PUBLIC cxx_std_20)
	set_target_properties(${target} PROPERTIES
		CXX_STANDARD 20
		CXX_STANDARD_REQUIRED ON
		CXX_EXTENSIONS OFF
	)

	target_compile_options(${target} PRIVATE
		$<$<CXX_COMPILER_ID:GNU,Clang,AppleClang>:-Wall -Wextra -Wpedantic -Werror>
		# Angle-bracket headers are the standard library and SDKs. MSVC attributes their
		# diagnostics to the engine file that includes them. /W4 still applies to engine source.
		$<$<CXX_COMPILER_ID:MSVC>:/W4 /WX /external:anglebrackets /external:W0>
	)
endfunction()
