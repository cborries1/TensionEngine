#include "Tension/Renderer/ShadowMap.h"

#include <algorithm>
#include <cmath>

namespace Tension
{

	namespace
	{

		void BuildKernel(int tapCount, std::vector<Vector2>& offsets, std::vector<float>& weights)
		{
			offsets.resize(static_cast<std::size_t>(tapCount));
			weights.resize(static_cast<std::size_t>(tapCount));
			if (tapCount == 1)
			{
				offsets[0] = Vector2(0.0f);
				weights[0] = 1.0f;
				return;
			}

			constexpr float goldenAngle = 2.39996323f;
			float weightSum = 0.0f;
			for (int i = 0; i < tapCount; ++i)
			{
				const float radius = std::sqrt((static_cast<float>(i) + 0.5f) / static_cast<float>(tapCount));
				const float angle = static_cast<float>(i) * goldenAngle;
				offsets[static_cast<std::size_t>(i)] = Vector2(std::cos(angle), std::sin(angle)) * radius;
				const float weight = std::exp(-radius * radius / (2.0f * 0.45f * 0.45f));
				weights[static_cast<std::size_t>(i)] = weight;
				weightSum += weight;
			}

			for (float& weight : weights)
				weight /= weightSum;
		}

		Vector3 Corner(const Bounds& bounds, int index)
		{
			return Vector3((index & 1) != 0 ? bounds.Max.x : bounds.Min.x,
						   (index & 2) != 0 ? bounds.Max.y : bounds.Min.y,
						   (index & 4) != 0 ? bounds.Max.z : bounds.Min.z);
		}

	} // namespace

	std::string ShadowSettings::Validate() const
	{
		if (Resolution < 1 || Resolution > 8192)
			return "Shadow resolution must be from 1 to 8192";
		if (TapCount < 1 || TapCount > MaxPcfTaps)
			return "Shadow tap count must be from 1 to 16";
		if (DepthBias < 0.0f || NormalBias < 0.0f || LightSize < 0.0f || MaxSoftnessTexels < 0.0f)
			return "Shadow bias and softness must be non-negative";

		return {};
	}

	ShadowMap ShadowMap::Create(const Bounds& bounds, const DirectionalLight& light, const ShadowSettings& settings)
	{
		ShadowMap shadow;
		shadow.m_Settings = settings;
		BuildKernel(std::max(settings.TapCount, 1), shadow.m_PcfOffsets, shadow.m_PcfWeights);
		if (!bounds.Valid)
			return shadow;

		const Vector3 direction = SafeNormalize(light.Direction, Vector3(0.0f, -1.0f, 0.0f));
		const Vector3 center = bounds.Center();
		const float radius = std::max(glm::length(bounds.Size()) * 0.5f, 0.5f);
		const Vector3 up = std::abs(direction.y) > 0.9f ? Vector3(1.0f, 0.0f, 0.0f) : Vector3(0.0f, 1.0f, 0.0f);
		const Vector3 eye = center - direction * (radius * 2.0f + 1.0f);
		shadow.m_View = glm::lookAt(eye, center, up);

		float minX = 0.0f;
		float maxX = 0.0f;
		float minY = 0.0f;
		float maxY = 0.0f;
		float minZ = 0.0f;
		float maxZ = 0.0f;
		for (int i = 0; i < 8; ++i)
		{
			const Vector4 view = shadow.m_View * Vector4(Corner(bounds, i), 1.0f);
			if (i == 0)
			{
				minX = maxX = view.x;
				minY = maxY = view.y;
				minZ = maxZ = view.z;
				continue;
			}

			minX = std::min(minX, view.x);
			maxX = std::max(maxX, view.x);
			minY = std::min(minY, view.y);
			maxY = std::max(maxY, view.y);
			minZ = std::min(minZ, view.z);
			maxZ = std::max(maxZ, view.z);
		}

		const float xyPad = std::max(std::max(maxX - minX, maxY - minY) * 0.1f, 0.25f);
		float nearPlane = -maxZ;
		float farPlane = -minZ;
		const float depthPad = std::max((farPlane - nearPlane) * 0.1f, 0.25f);
		nearPlane = std::max(0.01f, nearPlane - depthPad);
		farPlane += depthPad;
		shadow.m_Projection = glm::ortho(minX - xyPad, maxX + xyPad, minY - xyPad, maxY + xyPad, nearPlane, farPlane);
		shadow.m_ViewProjection = shadow.m_Projection * shadow.m_View;
		return shadow;
	}

	float ShadowMap::PenumbraTexels(float receiverDepth, float blockerDepth) const
	{
		if (blockerDepth <= 1.0e-4f || m_Settings.LightSize <= 0.0f)
			return 0.0f;

		const float gap = std::max(receiverDepth - blockerDepth, 0.0f);
		return std::min(m_Settings.LightSize * gap / blockerDepth, m_Settings.MaxSoftnessTexels);
	}

	ShadowProjection ShadowMap::Project(Vector3 worldPosition, Vector3 normal) const
	{
		const Vector3 biased = worldPosition + SafeNormalize(normal, Vector3(0.0f, 1.0f, 0.0f)) * m_Settings.NormalBias;
		const Vector4 clip = m_ViewProjection * Vector4(biased, 1.0f);
		ShadowProjection projection;
		if (std::abs(clip.w) <= 1.0e-8f)
			return projection;

		const Vector3 ndc = Vector3(clip) / clip.w;
		projection.Uv = Vector2(ndc.x, ndc.y) * 0.5f + Vector2(0.5f);
		projection.Depth = ndc.z;
		projection.Inside = projection.Uv.x >= 0.0f && projection.Uv.x <= 1.0f && projection.Uv.y >= 0.0f &&
							projection.Uv.y <= 1.0f && projection.Depth >= 0.0f && projection.Depth <= 1.0f;
		return projection;
	}

	float ShadowMap::SampleDepth(const float* depth, Vector2 uv) const
	{
		if (depth == nullptr)
			return 1.0f;

		const int resolution = static_cast<int>(m_Settings.Resolution);
		const int x =
			std::clamp(static_cast<int>(std::floor(uv.x * static_cast<float>(resolution))), 0, resolution - 1);
		const int y =
			std::clamp(static_cast<int>(std::floor(uv.y * static_cast<float>(resolution))), 0, resolution - 1);
		return depth[static_cast<std::size_t>(y * resolution + x)];
	}

	float ShadowMap::SampleVisibility(const float* depth, Vector3 worldPosition, Vector3 normal) const
	{
		const ShadowProjection projection = Project(worldPosition, normal);
		if (!projection.Inside || m_PcfOffsets.empty())
			return 1.0f;

		const float resolution = static_cast<float>(std::max(m_Settings.Resolution, 1u));
		const Vector2 texel = Vector2(1.0f) / resolution;
		float blockerSum = 0.0f;
		float blockerWeight = 0.0f;
		for (std::size_t i = 0; i < m_PcfOffsets.size(); ++i)
		{
			const Vector2 uv = projection.Uv + m_PcfOffsets[i] * m_Settings.MaxSoftnessTexels * texel;
			if (uv.x < 0.0f || uv.y < 0.0f || uv.x > 1.0f || uv.y > 1.0f)
				continue;

			const float mapDepth = SampleDepth(depth, uv);
			if (mapDepth + m_Settings.DepthBias < projection.Depth)
			{
				blockerSum += mapDepth * m_PcfWeights[i];
				blockerWeight += m_PcfWeights[i];
			}
		}

		const float penumbra =
			blockerWeight > 0.0f ? PenumbraTexels(projection.Depth, blockerSum / blockerWeight) : 0.0f;
		float lit = 0.0f;
		for (std::size_t i = 0; i < m_PcfOffsets.size(); ++i)
		{
			const Vector2 uv = projection.Uv + m_PcfOffsets[i] * penumbra * texel;
			const float mapDepth = SampleDepth(depth, uv);
			const float visibility = mapDepth + m_Settings.DepthBias < projection.Depth ? 0.0f : 1.0f;
			lit += visibility * m_PcfWeights[i];
		}

		return lit;
	}

} // namespace Tension
