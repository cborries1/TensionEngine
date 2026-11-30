#pragma once

#include <string>
#include <string_view>
#include <vector>

namespace Tension
{

	// Quoted tokens share one encoding. A double quote wraps a token. Backslash escapes
	// \\, \", \n, \r, and \t. The scene file and the editor command line both use it.
	std::string Quote(std::string_view value);
	bool Tokenize(std::string_view line, std::vector<std::string>& tokens, std::string& error);

} // namespace Tension
