#include "Tension/Renderer/GltfImporter.h"

#include "Tension/Renderer/ImageDecoder.h"

#include <cgltf.h>

#include <cstring>
#include <cstdint>
#include <cstdlib>
#include <fstream>
#include <vector>

namespace Tension
{

	namespace
	{

		struct CgltfDocument
		{
			cgltf_data* Data = nullptr;

			CgltfDocument() = default;
			~CgltfDocument()
			{
				if (Data != nullptr)
					cgltf_free(Data);
			}

			CgltfDocument(const CgltfDocument&) = delete;
			CgltfDocument& operator=(const CgltfDocument&) = delete;
		};

		std::string ResultMessage(const char* action, cgltf_result result)
		{
			return std::string(action) + " failed (" + std::to_string(static_cast<int>(result)) + ")";
		}

		int TextureIndex(const cgltf_data* data, const cgltf_texture_view& view)
		{
			if (view.texture == nullptr)
				return -1;

			return static_cast<int>(view.texture - data->textures);
		}

		TextureSampler SamplerFromGltf(const cgltf_sampler* sampler)
		{
			TextureSampler result;
			if (sampler == nullptr)
				return result;

			const auto filter = [](cgltf_filter_type type, TextureFilter& filter, bool& mipLinear)
			{
				switch (type)
				{
					case cgltf_filter_type_nearest:
						filter = TextureFilter::Nearest;
						mipLinear = false;
						break;
					case cgltf_filter_type_linear:
						filter = TextureFilter::Linear;
						mipLinear = false;
						break;
					case cgltf_filter_type_nearest_mipmap_nearest:
						filter = TextureFilter::Nearest;
						mipLinear = false;
						break;
					case cgltf_filter_type_linear_mipmap_nearest:
						filter = TextureFilter::Linear;
						mipLinear = false;
						break;
					case cgltf_filter_type_nearest_mipmap_linear:
						filter = TextureFilter::Nearest;
						mipLinear = true;
						break;
					case cgltf_filter_type_linear_mipmap_linear:
						filter = TextureFilter::Linear;
						mipLinear = true;
						break;
					default:
						break;
				}
			};

			filter(sampler->min_filter, result.Minification, result.MipLinear);
			TextureFilter magnification = result.Magnification;
			bool ignored = false;
			filter(sampler->mag_filter, magnification, ignored);
			result.Magnification = magnification;

			const auto wrap = [](cgltf_wrap_mode mode)
			{
				switch (mode)
				{
					case cgltf_wrap_mode_clamp_to_edge:
						return TextureWrap::ClampToEdge;
					case cgltf_wrap_mode_mirrored_repeat:
						return TextureWrap::MirroredRepeat;
					default:
						return TextureWrap::Repeat;
				}
			};
			result.WrapU = wrap(sampler->wrap_s);
			result.WrapV = wrap(sampler->wrap_t);
			return result;
		}

		PbrMaterial MaterialFromGltf(const cgltf_data* data, const cgltf_material* material)
		{
			PbrMaterial result;
			if (material == nullptr)
				return result;

			if (material->name != nullptr)
				result.Name = material->name;

			const cgltf_pbr_metallic_roughness& pbr = material->pbr_metallic_roughness;
			result.BaseColorFactor = Vector4(pbr.base_color_factor[0], pbr.base_color_factor[1],
											 pbr.base_color_factor[2], pbr.base_color_factor[3]);
			result.MetallicFactor = SaturateFactor(pbr.metallic_factor);
			result.RoughnessFactor = SaturateFactor(pbr.roughness_factor);
			result.EmissiveFactor =
				Vector3(material->emissive_factor[0], material->emissive_factor[1], material->emissive_factor[2]);
			result.AlphaCutoff = material->alpha_cutoff;
			result.DoubleSided = material->double_sided != 0;
			result.Unlit = material->unlit != 0;
			result.NormalScale = material->normal_texture.scale;
			result.OcclusionStrength = material->occlusion_texture.scale;
			result.BaseColorTexture = TextureIndex(data, pbr.base_color_texture);
			result.MetallicRoughnessTexture = TextureIndex(data, pbr.metallic_roughness_texture);
			result.NormalTexture = TextureIndex(data, material->normal_texture);
			result.OcclusionTexture = TextureIndex(data, material->occlusion_texture);
			result.EmissiveTexture = TextureIndex(data, material->emissive_texture);

			switch (material->alpha_mode)
			{
				case cgltf_alpha_mode_mask:
					result.Alpha = AlphaMode::Mask;
					break;
				case cgltf_alpha_mode_blend:
					result.Alpha = AlphaMode::Blend;
					break;
				default:
					result.Alpha = AlphaMode::Opaque;
					break;
			}

			return result;
		}

		bool DecodeBase64(const char* base64, std::vector<std::uint8_t>& out)
		{
			std::string stripped;
			for (const char* cursor = base64; *cursor != '\0'; ++cursor)
			{
				if (*cursor == '=' || *cursor == '\n' || *cursor == '\r' || *cursor == ' ')
					continue;
				stripped.push_back(*cursor);
			}

			if (stripped.empty())
				return false;

			const cgltf_size decodedSize = (static_cast<cgltf_size>(stripped.size()) * 3u) / 4u;
			cgltf_options options = {};
			void* bytes = nullptr;
			const cgltf_result result = cgltf_load_buffer_base64(&options, decodedSize, stripped.c_str(), &bytes);
			if (result != cgltf_result_success || bytes == nullptr)
				return false;

			out.resize(decodedSize);
			std::memcpy(out.data(), bytes, decodedSize);
			free(bytes);
			return true;
		}

		bool ReadBinaryFile(const std::filesystem::path& path, std::vector<std::uint8_t>& out, std::string& error)
		{
			std::ifstream stream(path, std::ios::binary);
			if (!stream)
			{
				error = "glTF file is missing: " + path.string();
				return false;
			}

			stream.seekg(0, std::ios::end);
			const std::streamoff length = stream.tellg();
			if (length < 0)
			{
				error = "glTF file cannot be read: " + path.string();
				return false;
			}

			out.resize(static_cast<std::size_t>(length));
			stream.seekg(0, std::ios::beg);
			if (!out.empty())
				stream.read(reinterpret_cast<char*>(out.data()), static_cast<std::streamsize>(out.size()));
			if (!stream)
			{
				error = "glTF file cannot be read: " + path.string();
				return false;
			}

			return true;
		}

		std::filesystem::path ResolveUri(const std::filesystem::path& baseFile, const char* uri)
		{
			std::string decoded = uri;
			cgltf_decode_uri(decoded.data());
			decoded.resize(std::strlen(decoded.c_str()));
			const std::filesystem::path relative(decoded);
			if (relative.is_absolute())
				return relative;

			const std::filesystem::path directory =
				baseFile.has_parent_path() ? baseFile.parent_path() : std::filesystem::path(".");
			return directory / relative;
		}

		bool LoadImageBytes(const cgltf_image* image, const std::filesystem::path& baseFile,
							std::vector<std::uint8_t>& bytes, std::string& error)
		{
			if (image->buffer_view != nullptr)
			{
				const cgltf_buffer_view* view = image->buffer_view;
				if (view->buffer == nullptr || view->buffer->data == nullptr)
				{
					error = "glTF image buffer is missing";
					return false;
				}

				const auto* source = static_cast<const std::uint8_t*>(view->buffer->data) + view->offset;
				bytes.assign(source, source + view->size);
				return true;
			}

			if (image->uri == nullptr)
			{
				error = "glTF image has no data";
				return false;
			}

			if (std::strncmp(image->uri, "data:", 5) == 0)
			{
				const char* comma = std::strchr(image->uri, ',');
				if (comma == nullptr || !DecodeBase64(comma + 1, bytes))
				{
					error = "glTF image data URI is invalid";
					return false;
				}

				return true;
			}

			return ReadBinaryFile(ResolveUri(baseFile, image->uri), bytes, error);
		}

		bool LoadTextures(const cgltf_data* data, const std::filesystem::path& baseFile, Mesh& mesh, std::string& error)
		{
			mesh.Textures.reserve(data->textures_count);
			for (cgltf_size i = 0; i < data->textures_count; ++i)
			{
				const cgltf_texture& texture = data->textures[i];
				if (texture.image == nullptr)
				{
					error = "glTF texture has no image";
					return false;
				}

				std::vector<std::uint8_t> bytes;
				if (!LoadImageBytes(texture.image, baseFile, bytes, error))
					return false;

				Image image = ImageDecoder::Decode(bytes.data(), bytes.size(), error);
				if (!error.empty())
				{
					error = "glTF image decode failed: " + error;
					return false;
				}

				std::string name = texture.name != nullptr ? texture.name : "";
				mesh.Textures.push_back(
					Texture::FromImage(std::move(image), SamplerFromGltf(texture.sampler), std::move(name)));
			}

			return true;
		}

		const cgltf_accessor* FindAttribute(const cgltf_primitive& primitive, cgltf_attribute_type type)
		{
			for (cgltf_size i = 0; i < primitive.attributes_count; ++i)
			{
				if (primitive.attributes[i].type == type && primitive.attributes[i].index == 0)
					return primitive.attributes[i].data;
			}

			return nullptr;
		}

		bool ReadPrimitive(const cgltf_primitive& primitive, const Mat4& transform, MeshPrimitive& out,
						   std::string& error)
		{
			if (primitive.type != cgltf_primitive_type_triangles)
			{
				error = "glTF primitive is not triangles";
				return false;
			}

			const cgltf_accessor* positions = FindAttribute(primitive, cgltf_attribute_type_position);
			if (positions == nullptr || positions->count == 0)
			{
				error = "glTF primitive is missing positions";
				return false;
			}

			const cgltf_accessor* normals = FindAttribute(primitive, cgltf_attribute_type_normal);
			const cgltf_accessor* tangents = FindAttribute(primitive, cgltf_attribute_type_tangent);
			const cgltf_accessor* texcoords = FindAttribute(primitive, cgltf_attribute_type_texcoord);
			out.Vertices.resize(positions->count);
			for (cgltf_size i = 0; i < positions->count; ++i)
			{
				float position[3] = {};
				if (cgltf_accessor_read_float(positions, i, position, 3) == 0)
				{
					error = "glTF position accessor cannot be read";
					return false;
				}

				MeshVertex& vertex = out.Vertices[i];
				vertex.Position = Vector3(position[0], position[1], position[2]);
				if (normals != nullptr)
				{
					float normal[3] = {};
					cgltf_accessor_read_float(normals, i, normal, 3);
					vertex.Normal = Vector3(normal[0], normal[1], normal[2]);
				}
				if (tangents != nullptr)
				{
					float tangent[4] = {1.0f, 0.0f, 0.0f, 1.0f};
					cgltf_accessor_read_float(tangents, i, tangent, 4);
					vertex.Tangent = Vector4(tangent[0], tangent[1], tangent[2], tangent[3]);
				}
				if (texcoords != nullptr)
				{
					float uv[2] = {};
					cgltf_accessor_read_float(texcoords, i, uv, 2);
					vertex.TexCoord = Vector2(uv[0], uv[1]);
				}
			}

			if (primitive.indices != nullptr)
			{
				out.Indices.resize(primitive.indices->count);
				for (cgltf_size i = 0; i < primitive.indices->count; ++i)
				{
					cgltf_uint index = 0;
					if (cgltf_accessor_read_uint(primitive.indices, i, &index, 1) == 0)
					{
						error = "glTF index accessor cannot be read";
						return false;
					}
					out.Indices[i] = index;
				}
			}
			else
			{
				out.Indices.resize(positions->count);
				for (cgltf_size i = 0; i < positions->count; ++i)
					out.Indices[i] = static_cast<std::uint32_t>(i);
			}

			out.LocalToWorld = transform;
			if (tangents == nullptr)
				GenerateTangents(out);

			return true;
		}

		void AppendNode(const cgltf_data* data, const cgltf_node* node, Mesh& mesh, std::string& error)
		{
			if (!error.empty() || node == nullptr)
				return;

			if (node->mesh != nullptr)
			{
				cgltf_float matrix[16];
				cgltf_node_transform_world(node, matrix);
				Mat4 transform(1.0f);
				std::memcpy(&transform[0][0], matrix, sizeof(matrix));
				for (cgltf_size i = 0; i < node->mesh->primitives_count; ++i)
				{
					MeshPrimitive primitive;
					if (!ReadPrimitive(node->mesh->primitives[i], transform, primitive, error))
						return;

					if (node->mesh->primitives[i].material != nullptr)
						primitive.MaterialIndex =
							static_cast<std::uint32_t>(node->mesh->primitives[i].material - data->materials);
					else if (!mesh.Materials.empty())
						primitive.MaterialIndex = 0;

					mesh.Primitives.push_back(std::move(primitive));
				}
			}

			for (cgltf_size i = 0; i < node->children_count; ++i)
				AppendNode(data, node->children[i], mesh, error);
		}

	} // namespace

	GltfImport GltfImporter::ImportMemory(const void* data, std::size_t size, const std::filesystem::path& baseFile)
	{
		GltfImport import;
		if (data == nullptr || size == 0)
		{
			import.Error = "glTF data is empty";
			return import;
		}

		cgltf_options options = {};
		CgltfDocument document;
		const cgltf_result parsed = cgltf_parse(&options, data, size, &document.Data);
		if (parsed != cgltf_result_success || document.Data == nullptr)
		{
			import.Error = ResultMessage("glTF parse", parsed);
			return import;
		}

		const std::string basePath = baseFile.string();
		const cgltf_result buffers =
			cgltf_load_buffers(&options, document.Data, basePath.empty() ? nullptr : basePath.c_str());
		if (buffers != cgltf_result_success)
		{
			import.Error = ResultMessage("glTF buffer load", buffers);
			return import;
		}

		if (!LoadTextures(document.Data, baseFile, import.Asset, import.Error))
			return import;

		import.Asset.Materials.reserve(document.Data->materials_count);
		for (cgltf_size i = 0; i < document.Data->materials_count; ++i)
			import.Asset.Materials.push_back(MaterialFromGltf(document.Data, &document.Data->materials[i]));
		if (import.Asset.Materials.empty())
			import.Asset.Materials.push_back(PbrMaterial{});

		if (document.Data->scene != nullptr)
		{
			for (cgltf_size i = 0; i < document.Data->scene->nodes_count; ++i)
				AppendNode(document.Data, document.Data->scene->nodes[i], import.Asset, import.Error);
		}
		else
		{
			for (cgltf_size i = 0; i < document.Data->nodes_count; ++i)
			{
				if (document.Data->nodes[i].parent == nullptr)
					AppendNode(document.Data, &document.Data->nodes[i], import.Asset, import.Error);
			}
		}

		if (!import.Error.empty())
		{
			import.Asset = Mesh{};
			return import;
		}

		if (import.Asset.Name.empty() && document.Data->meshes_count > 0 && document.Data->meshes[0].name != nullptr)
			import.Asset.Name = document.Data->meshes[0].name;

		return import;
	}

	GltfImport GltfImporter::ImportFile(const std::filesystem::path& path)
	{
		std::vector<std::uint8_t> bytes;
		GltfImport import;
		if (!ReadBinaryFile(path, bytes, import.Error))
			return import;

		return ImportMemory(bytes.data(), bytes.size(), path);
	}

} // namespace Tension
