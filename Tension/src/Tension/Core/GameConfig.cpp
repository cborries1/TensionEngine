#include "Tension/Core/GameConfig.h"

#include "Tension/Core/QuotedText.h"

#include <charconv>
#include <fstream>
#include <sstream>
#include <vector>

namespace Tension
{

	namespace
	{

		bool ParseUnsigned(std::string_view text, std::uint32_t& value)
		{
			const std::from_chars_result result = std::from_chars(text.data(), text.data() + text.size(), value);
			return result.ec == std::errc() && result.ptr == text.data() + text.size();
		}

		bool ParseBool(std::string_view text, bool& value)
		{
			if (text == "1" || text == "true")
				value = true;
			else if (text == "0" || text == "false")
				value = false;
			else
				return false;
			return true;
		}

	} // namespace

	std::string GameConfig::Write() const
	{
		std::string text = "# Tension game settings\n";
		text += "title " + Quote(Title) + "\n";
		text += "start-scene " + Quote(StartScene) + "\n";
		text += "width " + std::to_string(Width) + "\n";
		text += "height " + std::to_string(Height) + "\n";
		text += std::string("fullscreen ") + (Fullscreen ? "1" : "0") + "\n";
		text += std::string("vsync ") + (VSync ? "1" : "0") + "\n";
		return text;
	}

	bool GameConfig::Parse(std::string_view text, GameConfig& config, std::string& error)
	{
		GameConfig parsed;
		std::size_t index = 0;
		int lineNumber = 0;
		while (index < text.size())
		{
			const std::size_t start = index;
			while (index < text.size() && text[index] != '\n')
				++index;
			std::string_view line = text.substr(start, index - start);
			if (index < text.size())
				++index;
			++lineNumber;
			if (!line.empty() && line.back() == '\r')
				line.remove_suffix(1);

			std::vector<std::string> tokens;
			if (!Tokenize(line, tokens, error))
			{
				error = "game.cfg line " + std::to_string(lineNumber) + ": " + error;
				return false;
			}
			if (tokens.empty() || tokens[0].starts_with('#'))
				continue;
			if (tokens.size() != 2)
			{
				error = "game.cfg line " + std::to_string(lineNumber) + ": expected a key and one value";
				return false;
			}

			const std::string& key = tokens[0];
			const std::string& value = tokens[1];
			bool ok = true;
			if (key == "title")
				parsed.Title = value;
			else if (key == "start-scene")
				parsed.StartScene = value;
			else if (key == "width")
				ok = ParseUnsigned(value, parsed.Width) && parsed.Width > 0;
			else if (key == "height")
				ok = ParseUnsigned(value, parsed.Height) && parsed.Height > 0;
			else if (key == "fullscreen")
				ok = ParseBool(value, parsed.Fullscreen);
			else if (key == "vsync")
				ok = ParseBool(value, parsed.VSync);
			else
			{
				error = "game.cfg line " + std::to_string(lineNumber) + ": unknown key " + key;
				return false;
			}

			if (!ok)
			{
				error = "game.cfg line " + std::to_string(lineNumber) + ": bad value for " + key;
				return false;
			}
		}

		if (parsed.StartScene.empty())
		{
			error = "game.cfg has no start-scene";
			return false;
		}
		config = std::move(parsed);
		return true;
	}

	bool GameConfig::Save(const std::filesystem::path& path, std::string& error) const
	{
		std::ofstream file(path, std::ios::binary);
		if (!file)
		{
			error = "Could not write " + path.generic_string();
			return false;
		}
		file << Write();
		return static_cast<bool>(file);
	}

	bool GameConfig::Load(const std::filesystem::path& path, GameConfig& config, std::string& error)
	{
		std::ifstream file(path, std::ios::binary);
		if (!file)
		{
			error = "Could not read " + path.generic_string();
			return false;
		}
		std::ostringstream buffer;
		buffer << file.rdbuf();
		return Parse(buffer.str(), config, error);
	}

} // namespace Tension
