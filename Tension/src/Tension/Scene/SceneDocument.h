#pragma once

#include "Tension/Scene/Scene.h"

#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

namespace Tension
{

	struct SceneDocumentResult
	{
		bool Ok = false;
		std::string Error;
	};

	// Text form of a scene. Version 1 starts with "tension-scene 1".
	// Each entity block ends with "end-entity". A script is a byte count followed by that many
	// bytes and a newline, so the source can contain any text. Relative mesh paths stay as authored.
	class SceneDocument
	{
	public:
		static constexpr int Version = 1;

		static SceneDocumentResult Write(const Scene& scene, std::string& text);
		static SceneDocumentResult Read(Scene& scene, std::string_view text);
		static SceneDocumentResult Save(const Scene& scene, const std::filesystem::path& path);
		static SceneDocumentResult Load(Scene& scene, const std::filesystem::path& path);

		// Applies one "setting <name> <value...>" line, already split into tokens, to settings.
		// Names: environment-intensity, environment-rotation, show-sky, background, shadows,
		// shadow-distance, shadow-softness, tonemap, bloom, bloom-strength, ao, ao-radius,
		// ao-intensity, antialiasing, vignette.
		static bool ApplySetting(const std::vector<std::string>& tokens, SceneSettings& settings, std::string& error);
	};

} // namespace Tension
