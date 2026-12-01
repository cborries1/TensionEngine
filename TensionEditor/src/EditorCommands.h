#pragma once

#include <cstdint>
#include <filesystem>
#include <functional>
#include <string>
#include <string_view>
#include <vector>

namespace Tension::Editor
{

	class EditorSession;

	struct CommandResult
	{
		bool Ok = false;
		std::string Error;
		// One entry for each command that ran. A query puts its payload after "ok ".
		std::vector<std::string> Output;
	};

	// Services a command needs from the host rather than the session.
	struct CommandHost
	{
		// Renders the current view at width x height and writes a PNG. Null when no GPU is available.
		std::function<bool(const std::filesystem::path& path, std::uint32_t width, std::uint32_t height,
						   std::string& error)>
			Screenshot;
	};

	// Line-oriented commands for EditorSession. Blank lines and lines that start with # are skipped.
	// Relative paths are resolved from baseDirectory, then from the session asset root.
	// The first failing command stops the script. docs/Commands.md lists every command.
	CommandResult ExecuteCommands(EditorSession& session, std::string_view text,
								  const std::filesystem::path& baseDirectory, const CommandHost* host = nullptr);
	CommandResult ExecuteCommandFile(EditorSession& session, const std::filesystem::path& path,
									 const CommandHost* host = nullptr);

} // namespace Tension::Editor
