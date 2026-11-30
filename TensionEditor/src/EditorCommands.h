#pragma once

#include <filesystem>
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

	// Line-oriented commands for EditorSession. Blank lines and lines that start with # are skipped.
	// Relative paths are resolved from baseDirectory, then from the session asset root.
	// The first failing command stops the script.
	CommandResult ExecuteCommands(EditorSession& session, std::string_view text,
								  const std::filesystem::path& baseDirectory);
	CommandResult ExecuteCommandFile(EditorSession& session, const std::filesystem::path& path);

} // namespace Tension::Editor
