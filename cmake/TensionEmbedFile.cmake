# Script mode: writes OUTPUT as a C++ translation unit holding the bytes of INPUT.
# Arguments: INPUT, OUTPUT, SYMBOL.

file(READ "${INPUT}" content HEX)
string(LENGTH "${content}" hex_length)
math(EXPR byte_count "${hex_length} / 2")

# Twenty bytes per line keeps the generated file readable in a diff tool.
string(REGEX REPLACE "([0-9a-f][0-9a-f])" "0x\\1," bytes "${content}")
string(REGEX REPLACE "((0x[0-9a-f][0-9a-f],){20})" "\\1\n\t" bytes "${bytes}")

file(WRITE "${OUTPUT}"
"// Generated from ${INPUT}. Do not edit.
#include <cstddef>

namespace Tension::Embedded
{
	extern const unsigned char ${SYMBOL}[];
	extern const std::size_t ${SYMBOL}Size;

	alignas(4) const unsigned char ${SYMBOL}[] = {
	${bytes}
	0x00};
	const std::size_t ${SYMBOL}Size = ${byte_count};
} // namespace Tension::Embedded
")
