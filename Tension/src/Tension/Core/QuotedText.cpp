#include "Tension/Core/QuotedText.h"

namespace Tension
{

	std::string Quote(std::string_view value)
	{
		std::string quoted;
		quoted.reserve(value.size() + 2);
		quoted.push_back('"');
		for (const char character : value)
		{
			switch (character)
			{
				case '\\':
				case '"':
					quoted.push_back('\\');
					quoted.push_back(character);
					break;
				case '\n':
					quoted += "\\n";
					break;
				case '\r':
					quoted += "\\r";
					break;
				case '\t':
					quoted += "\\t";
					break;
				default:
					quoted.push_back(character);
					break;
			}
		}

		quoted.push_back('"');
		return quoted;
	}

	bool Tokenize(std::string_view line, std::vector<std::string>& tokens, std::string& error)
	{
		tokens.clear();
		std::string current;
		bool inToken = false;
		bool quoted = false;
		bool closedQuote = false;

		for (std::size_t index = 0; index < line.size(); ++index)
		{
			const char character = line[index];
			if (quoted)
			{
				if (character == '\\')
				{
					if (index + 1 >= line.size())
					{
						error = "Unfinished escape in quoted text";
						return false;
					}

					const char escaped = line[++index];
					switch (escaped)
					{
						case 'n':
							current.push_back('\n');
							break;
						case 'r':
							current.push_back('\r');
							break;
						case 't':
							current.push_back('\t');
							break;
						case '\\':
						case '"':
							current.push_back(escaped);
							break;
						default:
							error = "Unknown escape in quoted text";
							return false;
					}
					continue;
				}

				if (character == '"')
				{
					quoted = false;
					closedQuote = true;
					inToken = true;
					continue;
				}

				current.push_back(character);
				continue;
			}

			if (character == '"')
			{
				if (inToken)
				{
					error = "Quote starts inside a token";
					return false;
				}

				quoted = true;
				inToken = true;
				continue;
			}

			if (character == ' ' || character == '\t' || character == '\r')
			{
				if (inToken)
				{
					tokens.push_back(std::move(current));
					current.clear();
					inToken = false;
					closedQuote = false;
				}
				continue;
			}

			if (closedQuote)
			{
				error = "Text follows a closing quote";
				return false;
			}

			current.push_back(character);
			inToken = true;
		}

		if (quoted)
		{
			error = "Unfinished quoted text";
			return false;
		}

		if (inToken)
			tokens.push_back(std::move(current));

		return true;
	}

} // namespace Tension
