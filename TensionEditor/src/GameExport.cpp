#include "GameExport.h"

#include "Tension/Scene/SceneDocument.h"

#include <fstream>
#include <iterator>
#include <unordered_map>
#include <utility>

namespace Tension::Editor
{

	namespace
	{

		std::filesystem::path ResolveAsset(const std::filesystem::path& root, const std::filesystem::path& path)
		{
			std::error_code error;
			if (path.is_absolute())
				return std::filesystem::is_regular_file(path, error) ? path : std::filesystem::path{};

			if (!root.empty())
			{
				const std::filesystem::path rooted = root / path;
				if (std::filesystem::is_regular_file(rooted, error))
					return rooted;
			}

			if (std::filesystem::is_regular_file(path, error))
				return path;
			return {};
		}

		std::string UniqueFileName(const std::filesystem::path& source, std::unordered_map<std::string, int>& used)
		{
			const std::string name = source.filename().string();
			int& count = used[name];
			++count;
			if (count == 1)
				return name;
			return std::to_string(count) + "-" + name;
		}

		bool CopyFile(const std::filesystem::path& source, const std::filesystem::path& destination,
					  std::string& error);

		bool CopyGltfDependencies(const std::filesystem::path& source, const std::filesystem::path& destination,
								  std::string& error)
		{
			if (source.extension() != ".gltf")
				return true;

			std::ifstream file(source, std::ios::binary);
			if (!file)
			{
				error = "Mesh file could not be read";
				return false;
			}

			const std::string text((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
			const std::string key = "\"uri\"";
			std::size_t index = 0;
			while ((index = text.find(key, index)) != std::string::npos)
			{
				index += key.size();
				while (index < text.size() && (text[index] == ' ' || text[index] == '\t' || text[index] == '\n' ||
											   text[index] == '\r' || text[index] == ':'))
					++index;
				if (index >= text.size() || text[index] != '"')
					continue;

				++index;
				const std::size_t end = text.find('"', index);
				if (end == std::string::npos)
				{
					error = "glTF uri is unfinished";
					return false;
				}

				const std::string uri = text.substr(index, end - index);
				index = end + 1;
				if (uri.empty() || uri.rfind("data:", 0) == 0)
					continue;

				const std::filesystem::path relative(uri);
				if (relative.is_absolute())
				{
					error = "glTF uri is absolute";
					return false;
				}

				const std::filesystem::path from = source.parent_path() / relative;
				const std::filesystem::path to = destination.parent_path() / relative;
				if (!std::filesystem::is_regular_file(from))
				{
					error = "glTF dependency is missing";
					return false;
				}
				if (!CopyFile(from, to, error))
					return false;
			}

			return true;
		}

		bool CopyFile(const std::filesystem::path& source, const std::filesystem::path& destination, std::string& error)
		{
			std::error_code filesystemError;
			std::filesystem::create_directories(destination.parent_path(), filesystemError);
			if (filesystemError)
			{
				error = filesystemError.message();
				return false;
			}

			std::filesystem::copy_file(source, destination, std::filesystem::copy_options::overwrite_existing,
									   filesystemError);
			if (filesystemError)
			{
				error = filesystemError.message();
				return false;
			}

			const std::filesystem::perms permissions = std::filesystem::status(source, filesystemError).permissions();
			if (!filesystemError)
				std::filesystem::permissions(destination, permissions, filesystemError);
			if (filesystemError)
			{
				error = filesystemError.message();
				return false;
			}

			return true;
		}

	} // namespace

	GameExportResult ExportGame(const GameExportRequest& request)
	{
		GameExportResult result;
		if (request.Source == nullptr)
		{
			result.Error = "Export has no scene";
			return result;
		}

		std::error_code filesystemError;
		if (!std::filesystem::is_regular_file(request.RuntimeExecutable, filesystemError) || filesystemError)
		{
			result.Error = "Runtime executable is missing";
			return result;
		}

		std::filesystem::create_directories(request.OutputDirectory, filesystemError);
		if (filesystemError)
		{
			result.Error = filesystemError.message();
			return result;
		}

		std::string text;
		const SceneDocumentResult written = SceneDocument::Write(*request.Source, text);
		if (!written.Ok)
		{
			result.Error = written.Error;
			return result;
		}

		Scene exported;
		const SceneDocumentResult read = SceneDocument::Read(exported, text);
		if (!read.Ok)
		{
			result.Error = read.Error;
			return result;
		}

		std::unordered_map<std::string, int> usedNames;
		for (const Entity entity : exported.GetEntities())
		{
			MeshComponent* mesh = exported.TryGetComponent<MeshComponent>(entity);
			if (mesh == nullptr || mesh->AssetPath.empty())
				continue;

			const std::filesystem::path source = ResolveAsset(request.AssetRoot, mesh->AssetPath);
			if (source.empty())
			{
				result.Error = "Mesh file is missing";
				return result;
			}

			const std::string fileName = UniqueFileName(source, usedNames);
			const std::filesystem::path destination = request.OutputDirectory / "assets" / fileName;
			if (!CopyFile(source, destination, result.Error))
				return result;
			if (!CopyGltfDependencies(source, destination, result.Error))
				return result;

			mesh->AssetPath = "assets/" + fileName;
		}

		const std::filesystem::path sceneFile = request.OutputDirectory / "game.tscene";
		const SceneDocumentResult saved = SceneDocument::Save(exported, sceneFile);
		if (!saved.Ok)
		{
			result.Error = saved.Error;
			return result;
		}

		const std::filesystem::path executable = request.OutputDirectory / request.RuntimeExecutable.filename();
		if (!CopyFile(request.RuntimeExecutable, executable, result.Error))
			return result;

		result.Ok = true;
		result.Executable = executable;
		result.SceneFile = sceneFile;
		return result;
	}

} // namespace Tension::Editor
