#include "Tension/Renderer/MeshLibrary.h"

#include "Tension/Renderer/GltfImporter.h"
#include "Tension/Renderer/PrimitiveMesh.h"

#include <format>
#include <utility>

namespace Tension
{

	namespace
	{

		std::filesystem::path AbsolutePath(const std::filesystem::path& path, std::string& error)
		{
			std::error_code filesystemError;
			const std::filesystem::path absolute = std::filesystem::absolute(path, filesystemError);
			if (filesystemError)
			{
				error = filesystemError.message();
				return {};
			}

			return absolute.lexically_normal();
		}

	} // namespace

	const MeshLibrary::CachedMesh* MeshLibrary::Import(const std::filesystem::path& path, std::string& error)
	{
		const std::filesystem::path absolute = AbsolutePath(path, error);
		if (absolute.empty())
			return nullptr;

		std::error_code filesystemError;
		if (!std::filesystem::is_regular_file(absolute, filesystemError) || filesystemError)
		{
			error = "Mesh file is missing";
			return nullptr;
		}

		const std::filesystem::file_time_type time = std::filesystem::last_write_time(absolute, filesystemError);
		if (filesystemError)
		{
			error = filesystemError.message();
			return nullptr;
		}

		const std::uintmax_t size = std::filesystem::file_size(absolute, filesystemError);
		if (filesystemError)
		{
			error = filesystemError.message();
			return nullptr;
		}

		const std::string cacheKey = absolute.string();
		const auto found = m_Meshes.find(cacheKey);
		if (found != m_Meshes.end() && found->second.Time == time && found->second.Size == size)
			return &found->second;

		const GltfImport imported = GltfImporter::ImportFile(absolute);
		if (!imported.Ok())
		{
			error = imported.Error.empty() ? "Mesh import failed" : imported.Error;
			return nullptr;
		}

		CachedMesh cached;
		cached.Time = time;
		cached.Size = size;
		cached.Asset = imported.Asset;
		cached.Asset.Revision = NextAssetRevision();
		const auto stored = m_Meshes.insert_or_assign(cacheKey, std::move(cached));
		return &stored.first->second;
	}

	const Mesh* MeshLibrary::Load(const std::filesystem::path& path, std::string& error)
	{
		error.clear();
		const CachedMesh* cached = Import(path, error);
		if (cached == nullptr)
			return nullptr;
		return &cached->Asset;
	}

	const Mesh* MeshLibrary::Shape(const PrimitiveComponent& primitive)
	{
		const char* shapeName = "cube";
		if (primitive.Shape == PrimitiveShape::Sphere)
			shapeName = "sphere";
		else if (primitive.Shape == PrimitiveShape::Plane)
			shapeName = "plane";

		const std::string key =
			std::format("{}|{:.9g}|{:.9g}|{:.9g}", shapeName, primitive.Size.x, primitive.Size.y, primitive.Size.z);

		const auto found = m_Shapes.find(key);
		if (found != m_Shapes.end())
			return &found->second;

		Mesh mesh = CreatePrimitiveMesh(primitive);
		mesh.Revision = NextAssetRevision();
		const auto stored = m_Shapes.insert_or_assign(key, std::move(mesh));
		return &stored.first->second;
	}

} // namespace Tension
