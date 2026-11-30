#include "Tension/Renderer/Renderer.h"

namespace Tension
{

	namespace
	{

		Bounds WorldBounds(const RenderWorld& world)
		{
			Bounds bounds;
			for (const RenderInstance& instance : world.Instances)
			{
				if (instance.Geometry == nullptr)
					continue;

				bounds.Expand(instance.Geometry->ComputeBounds(instance.Transform));
			}

			return bounds;
		}

		std::uint32_t CountPrimitives(const RenderWorld& world)
		{
			std::uint32_t count = 0;
			for (const RenderInstance& instance : world.Instances)
			{
				if (instance.Geometry == nullptr)
					continue;

				count += static_cast<std::uint32_t>(instance.Geometry->Primitives.size());
			}

			return count;
		}

	} // namespace

	Renderer::Renderer(GraphicsDevice& device) : m_Device(device), m_NeutralEnvironment(ImageBasedLight::Neutral()) {}

	RenderSubmission Renderer::Draw(const RenderWorld& world)
	{
		RenderSubmission submission;
		if (!world.SceneCamera.IsValid())
		{
			submission.Error = "Camera is not valid";
			return submission;
		}
		if (world.Width == 0 || world.Height == 0)
		{
			submission.Error = "Frame size is empty";
			return submission;
		}

		submission.Error = world.Shadows.Validate();
		if (!submission.Error.empty())
			return submission;
		submission.Error = world.AmbientOcclusion.Validate();
		if (!submission.Error.empty())
			return submission;

		for (const RenderInstance& instance : world.Instances)
		{
			if (instance.Geometry == nullptr)
			{
				submission.Error = "Render instance is missing a mesh";
				return submission;
			}
		}

		const Bounds bounds = WorldBounds(world);
		const std::uint32_t primitiveCount = CountPrimitives(world);
		if (primitiveCount > 0 && glm::length(world.Sun.Direction) <= 1.0e-6f)
		{
			submission.Error = "Directional light direction is zero";
			return submission;
		}
		if (world.Environment != nullptr && !world.Environment->IsValid())
		{
			submission.Error = "Image-based light is empty";
			return submission;
		}

		PreparedFrame frame;
		frame.View = world.SceneCamera.View();
		frame.Projection = world.SceneCamera.Projection();
		frame.Hdr = world.Hdr;
		frame.Width = world.Width;
		frame.Height = world.Height;
		frame.PrimitiveCount = primitiveCount;
		frame.SceneBounds = bounds;
		frame.AmbientOcclusion = world.AmbientOcclusion;
		frame.SsaoSamples = SsaoKernel::Create(world.AmbientOcclusion).Samples();
		frame.Shadows = world.Shadows;
		frame.ShadowsEnabled = bounds.Valid;
		if (bounds.Valid)
		{
			const ShadowMap shadow = ShadowMap::Create(bounds, world.Sun, world.Shadows);
			frame.ShadowView = shadow.View();
			frame.ShadowProjection = shadow.Projection();
			frame.ShadowViewProjection = shadow.ViewProjection();
			frame.ShadowPcfOffsets = shadow.PcfOffsets();
			frame.ShadowPcfWeights = shadow.PcfWeights();
		}

		frame.UsingNeutralEnvironment = world.Environment == nullptr;
		m_ActiveEnvironment = frame.UsingNeutralEnvironment ? &m_NeutralEnvironment : world.Environment;
		frame.Environment = m_ActiveEnvironment;

		std::string executeError;
		submission.Gpu = m_Device.ExecutePbrFrame(world, frame, executeError);
		if (submission.Gpu == GpuSubmitStatus::Failed)
			submission.Error = std::move(executeError);

		submission.Frame = std::move(frame);
		return submission;
	}

} // namespace Tension
