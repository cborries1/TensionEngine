#include "GameExport.h"

#include <algorithm>
#include <cctype>
#include <system_error>

namespace Tension::Editor
{

	namespace
	{

		bool IsInside(const std::filesystem::path& child, const std::filesystem::path& parent)
		{
			const std::filesystem::path relative = child.lexically_relative(parent);
			return !relative.empty() && *relative.begin() != "..";
		}

		bool IsEditorFile(const std::filesystem::path& path)
		{
			std::string extension = path.extension().string();
			std::transform(extension.begin(), extension.end(), extension.begin(),
						   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
			return extension == ".log" || extension == ".ini" || extension == ".tmp";
		}

	} // namespace

	std::string ExecutableName(const std::string& title)
	{
		std::string name;
		for (const char character : title)
		{
			const unsigned char value = static_cast<unsigned char>(character);
			if (std::isalnum(value) != 0 || character == ' ' || character == '-' || character == '_')
				name += character;
		}
		while (!name.empty() && name.back() == ' ')
			name.pop_back();
		while (!name.empty() && name.front() == ' ')
			name.erase(name.begin());
		return name.empty() ? std::string("Game") : name;
	}

	GameExportResult ExportGame(const GameExportRequest& request)
	{
		GameExportResult result;
		std::error_code error;

		const std::filesystem::path project = std::filesystem::weakly_canonical(request.ProjectDirectory, error);
		if (error || !std::filesystem::is_directory(project))
		{
			result.Error = "Project directory does not exist";
			return result;
		}
		const std::filesystem::path scene = std::filesystem::weakly_canonical(request.StartScene, error);
		if (error || !std::filesystem::is_regular_file(scene))
		{
			result.Error = "Save the scene before exporting";
			return result;
		}
		if (!IsInside(scene, project))
		{
			result.Error = "The start scene must be inside the project directory";
			return result;
		}
		if (!std::filesystem::is_regular_file(request.RuntimeExecutable, error))
		{
			result.Error = "Runtime executable is missing: " + request.RuntimeExecutable.generic_string();
			return result;
		}

		const std::filesystem::path output = std::filesystem::weakly_canonical(request.OutputDirectory, error);
		if (error || output.empty())
		{
			result.Error = "Output directory is not valid";
			return result;
		}
		if (output == project || IsInside(project, output))
		{
			result.Error = "The output directory cannot contain the project";
			return result;
		}

		std::filesystem::create_directories(output, error);
		if (error)
		{
			result.Error = "Output directory could not be created: " + error.message();
			return result;
		}

		const std::filesystem::path data = output / "data";
		std::filesystem::remove_all(data, error);
		error.clear();

		for (auto iterator = std::filesystem::recursive_directory_iterator(project, error);
			 !error && iterator != std::filesystem::recursive_directory_iterator(); iterator.increment(error))
		{
			const std::filesystem::path source = iterator->path();
			const std::filesystem::path canonical = std::filesystem::weakly_canonical(source, error);
			if (error)
				break;
			if (canonical == output || IsInside(canonical, output))
			{
				if (iterator->is_directory())
					iterator.disable_recursion_pending();
				continue;
			}
			if (!iterator->is_regular_file() || IsEditorFile(source))
				continue;

			const std::filesystem::path destination = data / source.lexically_relative(project);
			std::filesystem::create_directories(destination.parent_path(), error);
			if (!error)
				std::filesystem::copy_file(source, destination, std::filesystem::copy_options::overwrite_existing,
										   error);
			if (error)
			{
				result.Error = "Could not copy " + source.generic_string() + ": " + error.message();
				return result;
			}
			++result.FilesCopied;
		}
		if (error)
		{
			result.Error = "Could not read the project directory: " + error.message();
			return result;
		}

		const std::filesystem::path executable =
			output / (ExecutableName(request.Config.Title) + request.RuntimeExecutable.extension().string());
		std::filesystem::copy_file(request.RuntimeExecutable, executable,
								   std::filesystem::copy_options::overwrite_existing, error);
		if (error)
		{
			result.Error = "Could not copy the runtime: " + error.message();
			return result;
		}
		std::filesystem::permissions(executable,
									 std::filesystem::perms::owner_exec | std::filesystem::perms::group_exec |
										 std::filesystem::perms::others_exec,
									 std::filesystem::perm_options::add, error);
		error.clear();

		GameConfig config = request.Config;
		config.StartScene = (std::filesystem::path("data") / scene.lexically_relative(project)).generic_string();
		std::string writeError;
		if (!config.Save(output / GameConfig::FileName, writeError))
		{
			result.Error = writeError;
			return result;
		}

		result.Executable = executable;
		result.Ok = true;
		return result;
	}

} // namespace Tension::Editor
