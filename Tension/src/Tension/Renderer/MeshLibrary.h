#pragma once

#include "Tension/Renderer/Mesh.h"
#include "Tension/Scene/Components.h"

#include <cstdint>
#include <filesystem>
#include <string>
#include <unordered_map>

namespace Tension
{

	// Caches glTF and GLB imports and generated shapes.
	// Pointers stay valid until the library is destroyed. A changed file is imported again into the
	// same Mesh object with a new Revision.
	class MeshLibrary
	{
	public:
		const Mesh* Load(const std::filesystem::path& path, std::string& error);

		// Caches a generated primitive. The pointer stays valid until the library is destroyed.
		const Mesh* Shape(const PrimitiveComponent& primitive);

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
