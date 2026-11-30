#pragma once

#include "Tension/Renderer/Mesh.h"
#include "Tension/Scene/Components.h"

#include <cstdint>
#include <filesystem>
#include <string>
#include <unordered_map>

namespace Tension
{

	// Caches glTF and GLB imports. A material argument copies the mesh and replaces the
	// metallic-roughness factors, leaving textures and alpha mode on the imported materials.
	// Pointers stay valid until the library is destroyed. A changed file is imported again.
	class MeshLibrary
	{
	public:
		const Mesh* Load(const std::filesystem::path& path, std::string& error);
		const Mesh* LoadWithMaterial(const std::filesystem::path& path, const MaterialComponent& material,
									 std::string& error);

		// Caches a generated primitive. A material replaces the metallic-roughness factors.
		// The pointer stays valid until the library is destroyed.
		const Mesh* Shape(const PrimitiveComponent& primitive, const MaterialComponent* material);

	private:
		struct CachedMesh
		{
			std::filesystem::file_time_type Time{};
			std::uintmax_t Size = 0;
			Mesh Asset;
		};

		const CachedMesh* Import(const std::filesystem::path& path, std::string& error);

		std::unordered_map<std::string, CachedMesh> m_Meshes;
		std::unordered_map<std::string, Mesh> m_Shapes;
	};

} // namespace Tension
