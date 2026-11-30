#pragma once

#include "Tension/Renderer/Mesh.h"

#include <cstddef>
#include <filesystem>
#include <string>

namespace Tension
{

	struct GltfImport
	{
		Mesh Asset;
		std::string Error;

		bool Ok() const
		{
			return Error.empty();
		}
	};

	// Imports a glTF 2.0 or GLB document into a static mesh.
	// Materials use the metallic-roughness workflow. PNG and JPEG images are decoded.
	// Positions are the bind pose stored on the accessors. Node transforms are kept on each primitive.
	class GltfImporter
	{
	public:
		static GltfImport ImportMemory(const void* data, std::size_t size, const std::filesystem::path& baseFile);
		static GltfImport ImportFile(const std::filesystem::path& path);
	};

} // namespace Tension
