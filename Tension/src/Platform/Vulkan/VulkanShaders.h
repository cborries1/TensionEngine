#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace Tension
{

	struct SpirvBinary
	{
		std::vector<std::uint32_t> Words;
		std::string Error;
	};

	struct PbrShaderBinaries
	{
		SpirvBinary DepthVertex;
		SpirvBinary DepthFragment;
		SpirvBinary GeometryVertex;
		SpirvBinary GeometryFragment;
		SpirvBinary FullscreenVertex;
		SpirvBinary SsaoFragment;
		SpirvBinary BlurFragment;
		SpirvBinary TonemapFragment;

		bool Ok() const
		{
			return DepthVertex.Error.empty() && DepthFragment.Error.empty() && GeometryVertex.Error.empty() &&
				   GeometryFragment.Error.empty() && FullscreenVertex.Error.empty() && SsaoFragment.Error.empty() &&
				   BlurFragment.Error.empty() && TonemapFragment.Error.empty();
		}

		std::string FirstError() const;
	};

	PbrShaderBinaries CompilePbrShaderBinaries();

} // namespace Tension
