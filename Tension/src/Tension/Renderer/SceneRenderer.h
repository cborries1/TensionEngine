#pragma once

#include "Tension/Renderer/Image.h"
#include "Tension/Renderer/RenderScene.h"

#include <nvrhi/nvrhi.h>

#include <cstdint>
#include <memory>
#include <string>

namespace Tension
{

	// Draws a RenderScene into an offscreen display-encoded RGBA8 image.
	//
	// Passes: cascaded sun shadows, depth and normal prepass, SSAO with a depth-aware blur,
	// forward PBR shading (sun, point and spot lights, image-based light), sky, sorted transparent
	// surfaces, bloom, tonemapping, and FXAA. In the editor the grid and selection outline are drawn
	// over the result.
	//
	// Meshes and textures are uploaded once and kept until their Revision changes or the renderer
	// is destroyed. Image-based light is baked on the GPU when the environment changes.
	class SceneRenderer
	{
	public:
		explicit SceneRenderer(nvrhi::IDevice* device);
		~SceneRenderer();

		SceneRenderer(const SceneRenderer&) = delete;
		SceneRenderer& operator=(const SceneRenderer&) = delete;

		bool Initialize(std::string& error);

		// Records and submits one frame. width and height are the output size in pixels.
		void Render(const RenderScene& scene, std::uint32_t width, std::uint32_t height);

		// The last rendered frame. Valid until the next Render with a different size.
		nvrhi::ITexture* GetOutput() const;
		std::uint32_t GetWidth() const;
		std::uint32_t GetHeight() const;
		const RenderStats& GetStats() const;

		// Copies the last rendered frame to the CPU. Waits for the GPU.
		bool ReadOutput(Image& image, std::string& error);

		// Releases cached GPU copies of meshes and textures. Use after a scene unloads.
		void ClearAssetCache();

	private:
		struct Impl;
		std::unique_ptr<Impl> m_Impl;
	};

} // namespace Tension
