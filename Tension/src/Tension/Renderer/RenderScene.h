#pragma once

#include "Tension/Renderer/CascadedShadows.h"
#include "Tension/Renderer/EnvironmentLibrary.h"
#include "Tension/Renderer/Mesh.h"
#include "Tension/Renderer/TextureLibrary.h"

#include <cstdint>
#include <string>
#include <vector>

namespace Tension
{

	// Entity material values that replace the factors of every material on a mesh.
	struct RenderMaterialOverride
	{
		Vector4 BaseColor{1.0f};
		float Metallic = 0.0f;
		float Roughness = 0.5f;
		Vector3 Emissive{0.0f};
		// Replaces the base color texture when set. Sampled as sRGB.
		const TextureAsset* BaseColorTexture = nullptr;
		float UvScale = 1.0f;
		bool Unlit = false;
	};

	struct RenderItem
	{
		const Mesh* Geometry = nullptr;
		Mat4 Transform{1.0f};
		bool HasOverride = false;
		RenderMaterialOverride Override;
		bool CastShadows = true;
		// Drawn with the editor selection outline.
		bool Selected = false;
	};

	enum class RenderLightType : std::uint8_t
	{
		Point,
		Spot
	};

	struct RenderLight
	{
		RenderLightType Type = RenderLightType::Point;
		Vector3 Position{0.0f};
		// Spot lights shine along Direction.
		Vector3 Direction{0.0f, -1.0f, 0.0f};
		Vector3 Color{1.0f};
		float Intensity = 10.0f;
		float Range = 10.0f;
		// Cone half-angles in radians.
		float InnerAngle = 0.3f;
		float OuterAngle = 0.5f;
	};

	struct RenderSun
	{
		// The direction the light travels.
		Vector3 Direction{-0.4f, -1.0f, -0.3f};
		Vector3 Color{1.0f, 0.96f, 0.9f};
		float Intensity = 3.0f;
		bool CastShadows = true;
	};

	struct RenderEnvironment
	{
		// Equirectangular HDR image. Null uses the procedural sky lit by the sun.
		const EnvironmentImage* Hdri = nullptr;
		float Rotation = 0.0f;
		// Scales image-based lighting and the visible sky.
		float Intensity = 1.0f;
		bool ShowSky = true;
		Vector3 BackgroundColor{0.1f, 0.1f, 0.12f};
	};

	enum class Tonemapper : std::uint8_t
	{
		Aces = 0,
		AgX,
		None
	};

	struct PostProcessSettings
	{
		float Exposure = 1.0f;
		Tonemapper Tonemap = Tonemapper::Aces;
		bool Bloom = true;
		float BloomStrength = 0.04f;
		bool AmbientOcclusion = true;
		float AmbientOcclusionRadius = 0.5f;
		float AmbientOcclusionIntensity = 1.5f;
		bool AntiAliasing = true;
		float Vignette = 0.15f;
	};

	struct RenderView
	{
		Mat4 View{1.0f};
		// Right-handed, zero-to-one depth, Y up. The renderer flips Y for Vulkan.
		Mat4 Projection{1.0f};
		Vector3 Position{0.0f};
		float FovY = 1.0f;
		float NearPlane = 0.1f;
		float FarPlane = 500.0f;
	};

	struct RenderScene
	{
		RenderView Camera;
		std::vector<RenderItem> Items;
		std::vector<RenderLight> Lights;
		RenderSun Sun;
		bool HasSun = true;
		RenderEnvironment Environment;
		ShadowSettings Shadows;
		PostProcessSettings Post;
		bool ShowGrid = false;
		float Time = 0.0f;
	};

	struct RenderStats
	{
		std::uint32_t DrawCalls = 0;
		std::uint32_t Triangles = 0;
		std::uint32_t VisibleItems = 0;
		std::uint32_t CulledItems = 0;
	};

} // namespace Tension
