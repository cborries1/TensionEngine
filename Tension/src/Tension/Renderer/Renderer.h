#pragma once

#include "Tension/Platform/GraphicsDevice.h"
#include "Tension/Renderer/RenderWorld.h"

namespace Tension
{

	// Prepares a PBR frame on the CPU and submits it when the graphics device has been acquired.
	// Draw does not acquire a device. A submission with GpuSubmitStatus::NotAcquired still carries
	// the prepared shadow map, SSAO kernel, and HDR pipeline.
	class Renderer
	{
	public:
		explicit Renderer(GraphicsDevice& device);

		RenderSubmission Draw(const RenderWorld& world);

		// Environment used by the most recent prepared frame.
		// A world without an environment uses a neutral 0.5 radiance bake owned by the renderer.
		const ImageBasedLight& Environment() const
		{
			return m_ActiveEnvironment != nullptr ? *m_ActiveEnvironment : m_NeutralEnvironment;
		}

	private:
		GraphicsDevice& m_Device;
		ImageBasedLight m_NeutralEnvironment;
		const ImageBasedLight* m_ActiveEnvironment = nullptr;
	};

} // namespace Tension
