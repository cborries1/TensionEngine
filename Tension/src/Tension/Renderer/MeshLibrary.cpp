#include "Tension/Renderer/MeshLibrary.h"

#include "Tension/Renderer/GltfImporter.h"
#include "Tension/Renderer/PbrMaterial.h"
#include "Tension/Renderer/PrimitiveMesh.h"

#include <format>
#include <utility>

namespace Tension
{

	namespace
	{

		std::string MaterialKey(const MaterialComponent& material)
		{
			return std::format("{}|{:.9g}|{:.9g}|{:.9g}|{:.9g}|{:.9g}|{:.9g}|{:.9g}|{:.9g}|{:.9g}", material.Name,
							   material.BaseColorFactor.x, material.BaseColorFactor.y, material.BaseColorFactor.z,
							   material.BaseColorFactor.w, material.MetallicFactor, material.RoughnessFactor,
							   material.EmissiveFactor.x, material.EmissiveFactor.y, material.EmissiveFactor.z);
		}

		void ApplyMaterial(Mesh& mesh, const MaterialComponent& material)
		{
			if (mesh.Materials.empty())
				mesh.Materials.push_back(PbrMaterial{});

			for (PbrMaterial& slot : mesh.Materials)
			{
				slot.Name = material.Name;
				slot.BaseColorFactor = material.BaseColorFactor;
				slot.MetallicFactor = SaturateFactor(material.MetallicFactor);
				slot.RoughnessFactor = SaturateFactor(material.RoughnessFactor);
				slot.EmissiveFactor = material.EmissiveFactor;
			}
		}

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

	const Mesh* MeshLibrary::LoadWithMaterial(const std::filesystem::path& path, const MaterialComponent& material,
											  std::string& error)
	{
		error.clear();
		const CachedMesh* source = Import(path, error);
		if (source == nullptr)
			return nullptr;

		const std::filesystem::path absolute = AbsolutePath(path, error);
		if (absolute.empty())
			return nullptr;

		const std::string cacheKey = absolute.string() + "\n" + MaterialKey(material);
		const auto found = m_Meshes.find(cacheKey);
		if (found != m_Meshes.end() && found->second.Time == source->Time && found->second.Size == source->Size)
			return &found->second.Asset;

		CachedMesh cached;
		cached.Time = source->Time;
		cached.Size = source->Size;
		cached.Asset = source->Asset;
		ApplyMaterial(cached.Asset, material);
		const auto stored = m_Meshes.insert_or_assign(cacheKey, std::move(cached));
		return &stored.first->second.Asset;
	}

	const Mesh* MeshLibrary::Shape(const PrimitiveComponent& primitive, const MaterialComponent* material)
	{
		const char* shapeName = "cube";
		if (primitive.Shape == PrimitiveShape::Sphere)
			shapeName = "sphere";
		else if (primitive.Shape == PrimitiveShape::Plane)
			shapeName = "plane";

		std::string key =
			std::format("{}|{:.9g}|{:.9g}|{:.9g}", shapeName, primitive.Size.x, primitive.Size.y, primitive.Size.z);
		if (material != nullptr)
			key += "\n" + MaterialKey(*material);

		const auto found = m_Shapes.find(key);
		if (found != m_Shapes.end())
			return &found->second;

		Mesh mesh = CreatePrimitiveMesh(primitive);
		if (material != nullptr)
			ApplyMaterial(mesh, *material);
		const auto stored = m_Shapes.insert_or_assign(key, std::move(mesh));
		return &stored.first->second;
	}

} // namespace Tension
