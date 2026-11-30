#include "GuiDrawList.h"

#include <algorithm>
#include <cmath>

#if defined(__GNUC__) && !defined(__clang__)
#pragma GCC optimize("O2")
#endif

namespace Tension::Editor
{

	namespace
	{

		float Edge(float ax, float ay, float bx, float by, float px, float py)
		{
			return (px - ax) * (by - ay) - (py - ay) * (bx - ax);
		}

		std::uint8_t Sample(const GuiTexture* texture, int channel, float u, float v)
		{
			if (texture == nullptr || texture->Rgba == nullptr || texture->Width == 0 || texture->Height == 0)
				return 255;

			int x = static_cast<int>(u * static_cast<float>(texture->Width));
			int y = static_cast<int>(v * static_cast<float>(texture->Height));
			x = std::clamp(x, 0, static_cast<int>(texture->Width) - 1);
			y = std::clamp(y, 0, static_cast<int>(texture->Height) - 1);
			const std::size_t index = (static_cast<std::size_t>(y) * texture->Width + static_cast<std::size_t>(x)) * 4 +
									  static_cast<std::size_t>(channel);
			return texture->Rgba[index];
		}

		void BlendPixel(std::uint8_t* pixel, float red, float green, float blue, float alpha)
		{
			const float destinationA = static_cast<float>(pixel[3]) / 255.0f;
			const float outA = alpha + destinationA * (1.0f - alpha);
			const float outR = red * alpha + (static_cast<float>(pixel[0]) / 255.0f) * (1.0f - alpha);
			const float outG = green * alpha + (static_cast<float>(pixel[1]) / 255.0f) * (1.0f - alpha);
			const float outB = blue * alpha + (static_cast<float>(pixel[2]) / 255.0f) * (1.0f - alpha);
			pixel[0] = static_cast<std::uint8_t>(std::clamp(outR, 0.0f, 1.0f) * 255.0f + 0.5f);
			pixel[1] = static_cast<std::uint8_t>(std::clamp(outG, 0.0f, 1.0f) * 255.0f + 0.5f);
			pixel[2] = static_cast<std::uint8_t>(std::clamp(outB, 0.0f, 1.0f) * 255.0f + 0.5f);
			pixel[3] = static_cast<std::uint8_t>(std::clamp(outA, 0.0f, 1.0f) * 255.0f + 0.5f);
		}

		void DrawTriangle(const GuiVertex& v0, const GuiVertex& v1, const GuiVertex& v2, const GuiTexture* texture,
						  float clipMinX, float clipMinY, float clipMaxX, float clipMaxY, std::uint8_t* rgba,
						  std::uint32_t width, std::uint32_t height)
		{
			const float area = Edge(v0.X, v0.Y, v1.X, v1.Y, v2.X, v2.Y);
			if (std::abs(area) <= 1.0e-4f)
				return;

			const float minX = std::max(clipMinX, std::min(v0.X, std::min(v1.X, v2.X)));
			const float minY = std::max(clipMinY, std::min(v0.Y, std::min(v1.Y, v2.Y)));
			const float maxX = std::min(clipMaxX, std::max(v0.X, std::max(v1.X, v2.X)));
			const float maxY = std::min(clipMaxY, std::max(v0.Y, std::max(v1.Y, v2.Y)));
			int x0 = std::max(0, static_cast<int>(std::floor(minX)));
			int y0 = std::max(0, static_cast<int>(std::floor(minY)));
			int x1 = std::min(static_cast<int>(width), static_cast<int>(std::ceil(maxX)));
			int y1 = std::min(static_cast<int>(height), static_cast<int>(std::ceil(maxY)));
			if (x0 >= x1 || y0 >= y1)
				return;

			const bool flatTexel = v0.U == v1.U && v0.U == v2.U && v0.V == v1.V && v0.V == v2.V;
			const float texelR = flatTexel ? Sample(texture, 0, v0.U, v0.V) / 255.0f : 0.0f;
			const float texelG = flatTexel ? Sample(texture, 1, v0.U, v0.V) / 255.0f : 0.0f;
			const float texelB = flatTexel ? Sample(texture, 2, v0.U, v0.V) / 255.0f : 0.0f;
			const float texelA = flatTexel ? Sample(texture, 3, v0.U, v0.V) / 255.0f : 0.0f;

			for (int y = y0; y < y1; ++y)
			{
				for (int x = x0; x < x1; ++x)
				{
					const float px = static_cast<float>(x) + 0.5f;
					const float py = static_cast<float>(y) + 0.5f;
					const float w0 = Edge(v1.X, v1.Y, v2.X, v2.Y, px, py) / area;
					const float w1 = Edge(v2.X, v2.Y, v0.X, v0.Y, px, py) / area;
					const float w2 = Edge(v0.X, v0.Y, v1.X, v1.Y, px, py) / area;
					if (w0 < 0.0f || w1 < 0.0f || w2 < 0.0f)
						continue;

					float sourceR = 0.0f;
					float sourceG = 0.0f;
					float sourceB = 0.0f;
					float sourceA = 0.0f;
					const float red = (w0 * v0.R + w1 * v1.R + w2 * v2.R) / 255.0f;
					const float green = (w0 * v0.G + w1 * v1.G + w2 * v2.G) / 255.0f;
					const float blue = (w0 * v0.B + w1 * v1.B + w2 * v2.B) / 255.0f;
					const float alpha = (w0 * v0.A + w1 * v1.A + w2 * v2.A) / 255.0f;
					if (flatTexel)
					{
						sourceR = red * texelR;
						sourceG = green * texelG;
						sourceB = blue * texelB;
						sourceA = alpha * texelA;
					}
					else
					{
						const float u = w0 * v0.U + w1 * v1.U + w2 * v2.U;
						const float v = w0 * v0.V + w1 * v1.V + w2 * v2.V;
						sourceR = red * (Sample(texture, 0, u, v) / 255.0f);
						sourceG = green * (Sample(texture, 1, u, v) / 255.0f);
						sourceB = blue * (Sample(texture, 2, u, v) / 255.0f);
						sourceA = alpha * (Sample(texture, 3, u, v) / 255.0f);
					}
					if (sourceA <= 0.0f)
						continue;

					BlendPixel(rgba + (static_cast<std::size_t>(y) * width + static_cast<std::size_t>(x)) * 4, sourceR,
							   sourceG, sourceB, sourceA);
				}
			}
		}

	} // namespace

	void RasterizeGuiDrawList(const GuiDrawList& list, std::uint8_t* rgba, std::uint32_t width, std::uint32_t height)
	{
		if (rgba == nullptr || width == 0 || height == 0)
			return;

		for (const GuiCommand& command : list.Commands)
		{
			if (command.IndexCount < 3)
				continue;

			const float clipMinX = std::max(0.0f, command.ClipMinX);
			const float clipMinY = std::max(0.0f, command.ClipMinY);
			const float clipMaxX = std::min(static_cast<float>(width), command.ClipMaxX);
			const float clipMaxY = std::min(static_cast<float>(height), command.ClipMaxY);
			if (clipMinX >= clipMaxX || clipMinY >= clipMaxY)
				continue;

			for (std::uint32_t index = 0; index + 2 < command.IndexCount; index += 3)
			{
				const std::uint32_t base = command.IndexOffset + index;
				if (base + 2 >= list.Indices.size())
					break;

				const std::uint32_t i0 = list.Indices[base] + command.VertexOffset;
				const std::uint32_t i1 = list.Indices[base + 1] + command.VertexOffset;
				const std::uint32_t i2 = list.Indices[base + 2] + command.VertexOffset;
				if (i0 >= list.Vertices.size() || i1 >= list.Vertices.size() || i2 >= list.Vertices.size())
					continue;

				DrawTriangle(list.Vertices[i0], list.Vertices[i1], list.Vertices[i2], command.Texture, clipMinX,
							 clipMinY, clipMaxX, clipMaxY, rgba, width, height);
			}
		}
	}

} // namespace Tension::Editor
