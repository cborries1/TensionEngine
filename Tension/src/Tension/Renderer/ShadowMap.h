#pragma once

#include "Tension/Renderer/Bounds.h"
#include "Tension/Renderer/PbrBrdf.h"

#include <cstdint>
#include <string>
#include <vector>

namespace Tension
{

	// Directional shadow map. Softness comes from a Vogel-disk PCF kernel whose radius
	// grows with the gap between the receiver and the average blocker (PCSS).
	struct ShadowSettings
	{
		static constexpr int MaxPcfTaps = 16;

		std::uint32_t Resolution = 1024;
		int TapCount = 16;
		float DepthBias = 0.002f;
		float NormalBias = 0.02f;
		float LightSize = 8.0f;
		float MaxSoftnessTexels = 8.0f;

		std::string Validate() const;
	};

	struct ShadowProjection
	{
		Vector2 Uv{0.0f};
		float Depth = 0.0f;
		bool Inside = false;
	};

	class ShadowMap
	{
	public:
		static ShadowMap Create(const Bounds& bounds, const DirectionalLight& light, const ShadowSettings& settings);

		const Mat4& View() const
		{
			return m_View;
		}
		const Mat4& Projection() const
		{
			return m_Projection;
		}
		const Mat4& ViewProjection() const
		{
			return m_ViewProjection;
		}
		const ShadowSettings& Settings() const
		{
			return m_Settings;
		}
		const std::vector<Vector2>& PcfOffsets() const
		{
			return m_PcfOffsets;
		}
		const std::vector<float>& PcfWeights() const
		{
			return m_PcfWeights;
		}

		// Unit-disk offsets scaled into texels. Weights are normalized Gaussian weights.
		float PenumbraTexels(float receiverDepth, float blockerDepth) const;
		ShadowProjection Project(Vector3 worldPosition, Vector3 normal) const;

		// depth is a Resolution x Resolution image of zero-to-one depth. Row 0 is uv.y = 0.
		// Returns 1 when the point is lit and 0 when it is fully shadowed.
		float SampleVisibility(const float* depth, Vector3 worldPosition, Vector3 normal) const;

	private:
		float SampleDepth(const float* depth, Vector2 uv) const;

		Mat4 m_View{1.0f};
		Mat4 m_Projection{1.0f};
		Mat4 m_ViewProjection{1.0f};
		ShadowSettings m_Settings{};
		std::vector<Vector2> m_PcfOffsets;
		std::vector<float> m_PcfWeights;
	};

} // namespace Tension
