# Build-time embedding of binary files and SPIR-V shaders.
#
# tension_embed_file(<target> <symbol> <input>) adds a generated translation unit to <target>
# that defines `extern const unsigned char <symbol>[]` and `extern const std::size_t <symbol>Size`
# in namespace Tension::Embedded.
#
# tension_add_shaders(<target> <directory> <shader>...) compiles each GLSL file under <directory>
# with the glslang standalone compiler and embeds the SPIR-V. The stage comes from the extension:
# .vert, .frag, or .comp. The symbol is the file name with dots replaced by underscores.
# Files under <directory>/include are dependencies of every shader and are resolved by #include.

set(TENSION_EMBED_SCRIPT "${CMAKE_CURRENT_LIST_DIR}/TensionEmbedFile.cmake")

function(tension_embed_file target symbol input)
	set(output "${CMAKE_CURRENT_BINARY_DIR}/embedded/${symbol}.cpp")
	add_custom_command(
		OUTPUT "${output}"
		COMMAND "${CMAKE_COMMAND}" -DINPUT=${input} -DOUTPUT=${output} -DSYMBOL=${symbol}
			-P "${TENSION_EMBED_SCRIPT}"
		DEPENDS "${input}" "${TENSION_EMBED_SCRIPT}"
		COMMENT "Embedding ${symbol}"
		VERBATIM
	)
	target_sources(${target} PRIVATE "${output}")
endfunction()

function(tension_add_shaders target directory)
	file(GLOB shader_includes CONFIGURE_DEPENDS "${directory}/include/*.glsl")
	set(spirv_directory "${CMAKE_CURRENT_BINARY_DIR}/shaders")
	file(MAKE_DIRECTORY "${spirv_directory}")
	foreach(shader IN LISTS ARGN)
		set(source "${directory}/${shader}")
		string(REPLACE "." "_" symbol "${shader}")
		set(spirv "${spirv_directory}/${shader}.spv")
		add_custom_command(
			OUTPUT "${spirv}"
			COMMAND glslang-standalone -V --target-env vulkan1.2 -I${directory}/include
				-o "${spirv}" "${source}"
			DEPENDS "${source}" ${shader_includes} glslang-standalone
			COMMENT "Compiling shader ${shader}"
			VERBATIM
		)
		tension_embed_file(${target} "Shader_${symbol}" "${spirv}")
	endforeach()
endfunction()
