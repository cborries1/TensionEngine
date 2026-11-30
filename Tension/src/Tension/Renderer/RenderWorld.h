#pragma once

#include "Tension/Renderer/Camera.h"
#include "Tension/Renderer/HdrPipeline.h"
#include "Tension/Renderer/ImageBasedLight.h"
#include "Tension/Renderer/Mesh.h"
#include "Tension/Renderer/ShadowMap.h"
#include "Tension/Renderer/Ssao.h"

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace Tension
{

	struct RenderInstance
	{
		const Mesh* Geometry = nullptr;
		Mat4 Transform{1.0f};
	};

	struct RenderWorld
	{
		std::vector<RenderInstance> Instances;
		Camera SceneCamera;
		DirectionalLight Sun;
		const ImageBasedLight* Environment = nullptr;
		ShadowSettings Shadows{};
		SsaoSettings AmbientOcclusion{};
		HdrPipeline Hdr{};
		std::uint32_t Width = 1280;
		std::uint32_t Height = 720;
	};

	struct PreparedFrame
	{
		Mat4 View{1.0f};
		Mat4 Projection{1.0f};
		Mat4 ShadowView{1.0f};
		Mat4 ShadowProjection{1.0f};
		Mat4 ShadowViewProjection{1.0f};
		std::vector<Vector2> ShadowPcfOffsets;
		std::vector<float> ShadowPcfWeights;
		ShadowSettings Shadows{};
		bool ShadowsEnabled = false;
		std::vector<Vector3> SsaoSamples;
		SsaoSettings AmbientOcclusion{};
		HdrPipeline Hdr{};
		std::uint32_t Width = 0;
		std::uint32_t Height = 0;
		std::uint32_t PrimitiveCount = 0;
		Bounds SceneBounds{};
		bool UsingNeutralEnvironment = false;
		const ImageBasedLight* Environment = nullptr;
	};

	enum class GpuSubmitStatus
	{
		NotAcquired,
		Submitted,
		Failed
	};

	struct RenderSubmission
	{
		GpuSubmitStatus Gpu = GpuSubmitStatus::NotAcquired;
		std::optional<PreparedFrame> Frame;
		std::string Error;
	};

} // namespace Tension
