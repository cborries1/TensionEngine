#include "Tension/Renderer/PbrBrdf.h"

#include "Tension/Renderer/ImageBasedLight.h"

#include <algorithm>
#include <cmath>

namespace Tension
{

	namespace
	{

		float GeometrySchlickGgx(float nDot, float k)
		{
			return nDot / (nDot * (1.0f - k) + k + 1.0e-6f);
		}

		float Alpha(float roughness)
		{
			const float clamped = std::max(roughness, 0.0f);
			return std::max(clamped * clamped, 1.0e-4f);
		}

	} // namespace

	float PbrBrdf::DistributionGgx(float nDotH, float roughness)
	{
		const float alpha = Alpha(roughness);
		const float alpha2 = alpha * alpha;
		const float denominator = nDotH * nDotH * (alpha2 - 1.0f) + 1.0f;
		return alpha2 / (Pi * denominator * denominator);
	}

	float PbrBrdf::GeometrySmithDirect(float nDotV, float nDotL, float roughness)
	{
		const float remapped = roughness + 1.0f;
		const float k = (remapped * remapped) / 8.0f;
		return GeometrySchlickGgx(std::max(nDotV, 0.0f), k) * GeometrySchlickGgx(std::max(nDotL, 0.0f), k);
	}

	float PbrBrdf::GeometrySmithIbl(float nDotV, float nDotL, float roughness)
	{
		const float k = Alpha(roughness) / 2.0f;
		return GeometrySchlickGgx(std::max(nDotV, 0.0f), k) * GeometrySchlickGgx(std::max(nDotL, 0.0f), k);
	}

	Vector3 PbrBrdf::FresnelSchlick(float cosTheta, Vector3 f0)
	{
		const float factor = std::pow(1.0f - std::clamp(cosTheta, 0.0f, 1.0f), 5.0f);
		return f0 + (Vector3(1.0f) - f0) * factor;
	}

	Vector3 PbrBrdf::FresnelSchlickRoughness(float cosTheta, Vector3 f0, float roughness)
	{
		const Vector3 maximum = glm::max(Vector3(1.0f - roughness), f0);
		const float factor = std::pow(1.0f - std::clamp(cosTheta, 0.0f, 1.0f), 5.0f);
		return f0 + (maximum - f0) * factor;
	}

	Vector3 PbrBrdf::ImportanceSampleGgx(float u, float v, float roughness)
	{
		const float alpha = Alpha(roughness);
		const float phi = TwoPi * u;
		const float cosTheta = std::sqrt((1.0f - v) / (1.0f + (alpha * alpha - 1.0f) * v));
		const float sinTheta = std::sqrt(std::max(0.0f, 1.0f - cosTheta * cosTheta));
		return Vector3(sinTheta * std::cos(phi), sinTheta * std::sin(phi), cosTheta);
	}

	float PbrBrdf::DecodeSrgb(float encoded)
	{
		const float clamped = std::clamp(encoded, 0.0f, 1.0f);
		if (clamped <= 0.04045f)
			return clamped / 12.92f;

		return std::pow((clamped + 0.055f) / 1.055f, 2.4f);
	}

	Vector4 PbrBrdf::SampleTexture(const Texture* texture, Vector2 uv, bool srgb)
	{
		if (texture == nullptr || texture->IsEmpty())
			return Vector4(1.0f);

		const Image& image = texture->Base();
		const float u = WrapTextureCoordinate(uv.x, texture->Sampler.WrapU);
		const float v = WrapTextureCoordinate(uv.y, texture->Sampler.WrapV);
		if (image.IsFloat())
		{
			const Vector3 sample = image.SampleRgb32(u, v, texture->Sampler.Magnification == TextureFilter::Linear);
			return Vector4(sample, 1.0f);
		}

		const Vector4 sample = image.SampleRgba8(u, v, texture->Sampler.Magnification == TextureFilter::Linear);
		if (!srgb)
			return sample;

		return Vector4(DecodeSrgb(sample.x), DecodeSrgb(sample.y), DecodeSrgb(sample.z), sample.w);
	}

	bool PbrBrdf::PassesAlphaMask(const PbrMaterial& material, float alpha)
	{
		return material.Alpha != AlphaMode::Mask || alpha >= material.AlphaCutoff;
	}

	PbrShade PbrBrdf::Shade(const PbrMaterial& material, const std::vector<Texture>* textures, Vector2 uv,
							Vector3 normal, Vector3 viewDirection, const DirectionalLight& light, float shadow,
							const ImageBasedLight* environment)
	{
		const Texture* baseTexture = nullptr;
		const Texture* metalTexture = nullptr;
		const Texture* occlusionTexture = nullptr;
		const Texture* emissiveTexture = nullptr;
		if (textures != nullptr)
		{
			if (material.BaseColorTexture >= 0 && material.BaseColorTexture < static_cast<int>(textures->size()))
				baseTexture = &(*textures)[static_cast<std::size_t>(material.BaseColorTexture)];
			if (material.MetallicRoughnessTexture >= 0 &&
				material.MetallicRoughnessTexture < static_cast<int>(textures->size()))
				metalTexture = &(*textures)[static_cast<std::size_t>(material.MetallicRoughnessTexture)];
			if (material.OcclusionTexture >= 0 && material.OcclusionTexture < static_cast<int>(textures->size()))
				occlusionTexture = &(*textures)[static_cast<std::size_t>(material.OcclusionTexture)];
			if (material.EmissiveTexture >= 0 && material.EmissiveTexture < static_cast<int>(textures->size()))
				emissiveTexture = &(*textures)[static_cast<std::size_t>(material.EmissiveTexture)];
		}

		const Vector4 baseSample = SampleTexture(baseTexture, uv, true);
		const Vector3 albedo = Vector3(material.BaseColorFactor) * Vector3(baseSample);
		const float alpha = material.BaseColorFactor.w * baseSample.w;
		const Vector3 metalSample = Vector3(SampleTexture(metalTexture, uv, false));
		const float metallic = SaturateFactor(material.MetallicFactor * metalSample.z);
		const float roughness = SaturateFactor(material.RoughnessFactor * metalSample.y);
		const float occlusionSample = occlusionTexture != nullptr ? SampleTexture(occlusionTexture, uv, false).x : 1.0f;
		const float occlusion = 1.0f + material.OcclusionStrength * (occlusionSample - 1.0f);
		const Vector3 emission = material.EmissiveFactor * Vector3(SampleTexture(emissiveTexture, uv, true));

		PbrShade shade;
		shade.Alpha = alpha;
		if (material.Unlit)
		{
			shade.Direct = albedo;
			return shade;
		}

		const Vector3 n = SafeNormalize(normal, Vector3(0.0f, 1.0f, 0.0f));
		const Vector3 v = SafeNormalize(viewDirection, Vector3(0.0f, 0.0f, 1.0f));
		const Vector3 l = SafeNormalize(-light.Direction, Vector3(0.0f, 1.0f, 0.0f));
		const float nDotL = std::max(glm::dot(n, l), 0.0f);
		const float nDotV = std::max(glm::dot(n, v), 0.0f);
		const float visibility = std::clamp(shadow, 0.0f, 1.0f);
		const Vector3 f0 = glm::mix(Vector3(0.04f), albedo, metallic);
		const Vector3 radiance = light.Color * std::max(light.Intensity, 0.0f);

		if (nDotL > 0.0f && visibility > 0.0f)
		{
			const Vector3 h = SafeNormalize(v + l, n);
			const float nDotH = std::max(glm::dot(n, h), 0.0f);
			const float vDotH = std::max(glm::dot(v, h), 0.0f);
			const float distribution = DistributionGgx(nDotH, roughness);
			const float geometry = GeometrySmithDirect(nDotV, nDotL, roughness);
			const Vector3 fresnel = FresnelSchlick(vDotH, f0);
			const Vector3 specular =
				(distribution * geometry * fresnel) / (4.0f * std::max(nDotV, 1.0e-4f) * std::max(nDotL, 1.0e-4f));
			const Vector3 diffuse = (Vector3(1.0f) - fresnel) * (1.0f - metallic) * albedo / Pi;
			shade.Direct = (diffuse + specular) * radiance * nDotL * visibility;
		}

		shade.Direct += emission;

		if (environment != nullptr && environment->IsValid())
		{
			const Vector3 fresnel = FresnelSchlickRoughness(nDotV, f0, roughness);
			const Vector3 kD = (Vector3(1.0f) - fresnel) * (1.0f - metallic);
			const Vector3 irradiance = environment->SampleIrradiance(n);
			const Vector3 reflection = glm::reflect(-v, n);
			const Vector3 prefiltered = environment->SampleSpecular(reflection, roughness);
			const Vector2 brdf = environment->SampleBrdf(nDotV, roughness);
			const Vector3 diffuse = kD * albedo * irradiance;
			const Vector3 specular = prefiltered * (f0 * brdf.x + Vector3(brdf.y));
			shade.Indirect = (diffuse + specular) * occlusion;
		}

		return shade;
	}

} // namespace Tension
