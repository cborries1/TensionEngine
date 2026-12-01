#include "Tension/Scene/SceneDocument.h"

#include "Tension/Core/QuotedText.h"

#include <algorithm>
#include <charconv>
#include <cmath>
#include <format>
#include <fstream>
#include <sstream>
#include <unordered_set>
#include <utility>

namespace Tension
{

	namespace
	{

		struct ParsedEntity
		{
			std::string Tag = "Entity";
			bool Prefab = false;
			std::string PrefabName;
			int ParentOrdinal = 0;
			bool HasTransform = false;
			Vector3 Translation{0.0f};
			Vector3 Rotation{0.0f};
			Vector3 Scale{1.0f};
			bool HasRigidBody = false;
			RigidBodyComponent RigidBody{};
			bool HasBox = false;
			BoxColliderComponent Box{};
			bool HasSphere = false;
			SphereColliderComponent Sphere{};
			bool HasCapsule = false;
			CapsuleColliderComponent Capsule{};
			bool HasMesh = false;
			MeshComponent Mesh{};
			bool HasSound = false;
			SoundComponent Sound{};
			bool HasPrimitive = false;
			PrimitiveComponent Primitive{};
			bool HasMaterial = false;
			MaterialComponent Material{};
			bool HasCamera = false;
			CameraComponent Camera{};
			bool HasLight = false;
			DirectionalLightComponent Light{};
			bool HasPointLight = false;
			PointLightComponent PointLight{};
			bool HasSpotLight = false;
			SpotLightComponent SpotLight{};
			bool HasScript = false;
			ScriptComponent Script{};
		};

		struct ParsedScene
		{
			bool HasGravity = false;
			Vector3 Gravity{0.0f, -9.81f, 0.0f};
			SceneSettings Settings;
			std::vector<ParsedEntity> Entities;
		};

		struct Cursor
		{
			std::string_view Text;
			std::size_t Index = 0;

			bool Done() const
			{
				return Index >= Text.size();
			}

			bool ReadLine(std::string_view& line)
			{
				if (Done())
					return false;

				const std::size_t start = Index;
				while (Index < Text.size() && Text[Index] != '\n')
					++Index;

				line = Text.substr(start, Index - start);
				if (!line.empty() && line.back() == '\r')
					line.remove_suffix(1);
				if (Index < Text.size() && Text[Index] == '\n')
					++Index;
				return true;
			}

			bool ReadBytes(std::size_t count, std::string& out, std::string& error)
			{
				if (count > Text.size() - Index)
				{
					error = "Script extends past the end of the scene";
					return false;
				}

				out.assign(Text.data() + Index, count);
				Index += count;
				if (Index < Text.size() && Text[Index] == '\r')
					++Index;
				if (Index >= Text.size() || Text[Index] != '\n')
				{
					error = "Script byte count is not followed by a newline";
					return false;
				}

				++Index;
				return true;
			}
		};

		bool IsComment(std::string_view line)
		{
			std::size_t index = 0;
			while (index < line.size() && (line[index] == ' ' || line[index] == '\t'))
				++index;
			return index >= line.size() || line[index] == '#';
		}

		bool ParseFloat(std::string_view text, float& value)
		{
			const char* begin = text.data();
			const char* end = text.data() + text.size();
			const std::from_chars_result result = std::from_chars(begin, end, value);
			return result.ec == std::errc() && result.ptr == end && std::isfinite(value);
		}

		bool ParseFloats(const std::vector<std::string>& tokens, std::size_t first, std::size_t count, float* values,
						 std::string& error)
		{
			if (tokens.size() != first + count)
			{
				error = "Wrong number of values for " + tokens[0];
				return false;
			}

			for (std::size_t index = 0; index < count; ++index)
			{
				if (!ParseFloat(tokens[first + index], values[index]))
				{
					error = "Expected a number for " + tokens[0];
					return false;
				}
			}

			return true;
		}

		bool ParseFlag(std::string_view text, bool& value, std::string& error)
		{
			if (text == "0")
			{
				value = false;
				return true;
			}
			if (text == "1")
			{
				value = true;
				return true;
			}

			error = "Expected 0 or 1";
			return false;
		}

		std::optional<BodyType> ParseBodyType(std::string_view name)
		{
			if (name == "static")
				return BodyType::Static;
			if (name == "kinematic")
				return BodyType::Kinematic;
			if (name == "dynamic")
				return BodyType::Dynamic;
			return std::nullopt;
		}

		const char* BodyTypeName(BodyType type)
		{
			switch (type)
			{
				case BodyType::Static:
					return "static";
				case BodyType::Kinematic:
					return "kinematic";
				case BodyType::Dynamic:
					return "dynamic";
			}

			return "dynamic";
		}

		std::string FormatFloat(float value)
		{
			return std::format("{:.9g}", value);
		}

		std::string FormatVector(Vector3 value)
		{
			return FormatFloat(value.x) + " " + FormatFloat(value.y) + " " + FormatFloat(value.z);
		}

		bool RequireFinite(Vector3 value, std::string_view label, std::string& error)
		{
			if (std::isfinite(value.x) && std::isfinite(value.y) && std::isfinite(value.z))
				return true;
			error = std::string(label) + " is not finite";
			return false;
		}

		bool ParseEntityLine(ParsedEntity& entity, const std::vector<std::string>& tokens, Cursor& cursor,
							 std::string& error)
		{
			const std::string& keyword = tokens[0];
			if (keyword == "tag")
			{
				if (tokens.size() != 2)
				{
					error = "tag expects a quoted name";
					return false;
				}
				entity.Tag = tokens[1];
				return true;
			}

			if (keyword == "prefab")
			{
				if (tokens.size() != 2)
				{
					error = "prefab expects 0 or 1";
					return false;
				}
				return ParseFlag(tokens[1], entity.Prefab, error);
			}

			if (keyword == "prefab-name")
			{
				if (tokens.size() != 2 || tokens[1].empty())
				{
					error = "prefab-name expects a name";
					return false;
				}
				entity.PrefabName = tokens[1];
				return true;
			}

			if (keyword == "parent")
			{
				if (tokens.size() != 2)
				{
					error = "parent expects an entity number";
					return false;
				}
				int ordinal = 0;
				const char* begin = tokens[1].data();
				const char* end = tokens[1].data() + tokens[1].size();
				const std::from_chars_result parsed = std::from_chars(begin, end, ordinal);
				if (parsed.ec != std::errc() || parsed.ptr != end || ordinal < 1)
				{
					error = "parent is not an entity number";
					return false;
				}
				entity.ParentOrdinal = ordinal;
				return true;
			}

			if (keyword == "translation" || keyword == "rotation" || keyword == "scale")
			{
				float values[3] = {};
				if (!ParseFloats(tokens, 1, 3, values, error))
					return false;
				const Vector3 vector(values[0], values[1], values[2]);
				if (keyword == "translation")
					entity.Translation = vector;
				else if (keyword == "rotation")
					entity.Rotation = vector;
				else
					entity.Scale = vector;
				entity.HasTransform = true;
				return true;
			}

			if (keyword == "rigidbody")
			{
				if (tokens.size() != 13)
				{
					error = "rigidbody expects a type and eleven numbers";
					return false;
				}
				const std::optional<BodyType> type = ParseBodyType(tokens[1]);
				if (!type.has_value())
				{
					error = "Unknown rigid body type";
					return false;
				}

				float values[11] = {};
				for (std::size_t index = 0; index < 11; ++index)
				{
					if (!ParseFloat(tokens[index + 2], values[index]))
					{
						error = "rigidbody value is not a number";
						return false;
					}
				}

				bool gravity = true;
				bool locked = false;
				if (!ParseFlag(tokens[5], gravity, error) || !ParseFlag(tokens[6], locked, error))
					return false;

				entity.RigidBody.Type = *type;
				entity.RigidBody.Mass = values[0];
				entity.RigidBody.LinearDamping = values[1];
				entity.RigidBody.AngularDamping = values[2];
				entity.RigidBody.GravityEnabled = gravity;
				entity.RigidBody.RotationLocked = locked;
				entity.RigidBody.LinearVelocity = Vector3(values[5], values[6], values[7]);
				entity.RigidBody.AngularVelocity = Vector3(values[8], values[9], values[10]);
				entity.HasRigidBody = true;
				return true;
			}

			if (keyword == "box" || keyword == "sphere" || keyword == "capsule")
			{
				if (keyword == "box")
				{
					float values[9] = {};
					if (!ParseFloats(tokens, 1, 9, values, error))
						return false;
					entity.Box.HalfExtents = Vector3(values[0], values[1], values[2]);
					entity.Box.Offset = Vector3(values[3], values[4], values[5]);
					entity.Box.Friction = values[6];
					entity.Box.Restitution = values[7];
					if (!ParseFlag(tokens[9], entity.Box.IsTrigger, error))
						return false;
					entity.HasBox = true;
				}
				else if (keyword == "sphere")
				{
					float values[7] = {};
					if (!ParseFloats(tokens, 1, 7, values, error))
						return false;
					entity.Sphere.Radius = values[0];
					entity.Sphere.Offset = Vector3(values[1], values[2], values[3]);
					entity.Sphere.Friction = values[4];
					entity.Sphere.Restitution = values[5];
					if (!ParseFlag(tokens[7], entity.Sphere.IsTrigger, error))
						return false;
					entity.HasSphere = true;
				}
				else
				{
					float values[8] = {};
					if (!ParseFloats(tokens, 1, 8, values, error))
						return false;
					entity.Capsule.Radius = values[0];
					entity.Capsule.Height = values[1];
					entity.Capsule.Offset = Vector3(values[2], values[3], values[4]);
					entity.Capsule.Friction = values[5];
					entity.Capsule.Restitution = values[6];
					if (!ParseFlag(tokens[8], entity.Capsule.IsTrigger, error))
						return false;
					entity.HasCapsule = true;
				}

				return true;
			}

			if (keyword == "primitive")
			{
				if (tokens.size() != 5)
				{
					error = "primitive expects a shape and three sizes";
					return false;
				}
				if (tokens[1] == "cube")
					entity.Primitive.Shape = PrimitiveShape::Cube;
				else if (tokens[1] == "sphere")
					entity.Primitive.Shape = PrimitiveShape::Sphere;
				else if (tokens[1] == "plane")
					entity.Primitive.Shape = PrimitiveShape::Plane;
				else
				{
					error = "primitive shape is unknown";
					return false;
				}
				float values[3] = {};
				if (!ParseFloat(tokens[2], values[0]) || !ParseFloat(tokens[3], values[1]) ||
					!ParseFloat(tokens[4], values[2]))
				{
					error = "primitive size is not a number";
					return false;
				}
				entity.Primitive.Size = Vector3(values[0], values[1], values[2]);
				entity.HasPrimitive = true;
				return true;
			}

			if (keyword == "mesh")
			{
				if (tokens.size() != 2)
				{
					error = "mesh expects a path";
					return false;
				}
				entity.Mesh.AssetPath = tokens[1];
				entity.HasMesh = !entity.Mesh.AssetPath.empty();
				return true;
			}

			if (keyword == "sound")
			{
				if (tokens.size() != 5)
				{
					error = "sound expects a path, volume, loop, and play-on-start";
					return false;
				}
				float volume = 0.0f;
				bool loop = false;
				bool playOnStart = false;
				if (!ParseFloat(tokens[2], volume) || volume < 0.0f || volume > 1.0f ||
					!ParseFlag(tokens[3], loop, error) || !ParseFlag(tokens[4], playOnStart, error))
				{
					if (error.empty())
						error = "Sound volume must be from 0 to 1";
					return false;
				}
				entity.Sound.AssetPath = tokens[1];
				entity.Sound.Volume = volume;
				entity.Sound.Loop = loop;
				entity.Sound.PlayOnStart = playOnStart;
				entity.HasSound = !entity.Sound.AssetPath.empty();
				return true;
			}

			if (keyword == "material")
			{
				if (tokens.size() != 11)
				{
					error = "material expects a name and nine numbers";
					return false;
				}
				float values[9] = {};
				for (std::size_t index = 0; index < 9; ++index)
				{
					if (!ParseFloat(tokens[index + 2], values[index]))
					{
						error = "material value is not a number";
						return false;
					}
				}
				entity.Material.Name = tokens[1];
				entity.Material.BaseColorFactor = Vector4(values[0], values[1], values[2], values[3]);
				entity.Material.MetallicFactor = values[4];
				entity.Material.RoughnessFactor = values[5];
				entity.Material.EmissiveFactor = Vector3(values[6], values[7], values[8]);
				entity.HasMaterial = true;
				return true;
			}

			if (keyword == "camera")
			{
				if (tokens.size() != 5)
				{
					error = "camera expects field of view, near, far, and primary";
					return false;
				}
				float values[3] = {};
				if (!ParseFloat(tokens[1], values[0]) || !ParseFloat(tokens[2], values[1]) ||
					!ParseFloat(tokens[3], values[2]))
				{
					error = "camera value is not a number";
					return false;
				}
				if (tokens[4] != "0" && tokens[4] != "1")
				{
					error = "camera primary is not 0 or 1";
					return false;
				}
				entity.Camera.FieldOfView = values[0];
				entity.Camera.NearPlane = values[1];
				entity.Camera.FarPlane = values[2];
				entity.Camera.Primary = tokens[4] == "1";
				entity.HasCamera = true;
				return true;
			}

			if (keyword == "light")
			{
				if (tokens.size() != 5 && tokens.size() != 6)
				{
					error = "light expects a color, an intensity, and an optional shadow flag";
					return false;
				}
				if (tokens.size() == 6 && !ParseFlag(tokens[5], entity.Light.CastShadows, error))
					return false;
				float values[4] = {};
				for (std::size_t index = 0; index < 4; ++index)
				{
					if (!ParseFloat(tokens[index + 1], values[index]))
					{
						error = "light value is not a number";
						return false;
					}
				}
				entity.Light.Color = Vector3(values[0], values[1], values[2]);
				entity.Light.Intensity = values[3];
				entity.HasLight = true;
				return true;
			}

			if (keyword == "script-name")
			{
				if (tokens.size() != 2)
				{
					error = "script-name expects a name";
					return false;
				}
				entity.Script.Name = tokens[1];
				return true;
			}

			if (keyword == "point-light")
			{
				float values[5] = {};
				if (!ParseFloats(tokens, 1, 5, values, error))
					return false;
				entity.PointLight.Color = Vector3(values[0], values[1], values[2]);
				entity.PointLight.Intensity = values[3];
				entity.PointLight.Range = values[4];
				entity.HasPointLight = true;
				return true;
			}

			if (keyword == "spot-light")
			{
				float values[7] = {};
				if (!ParseFloats(tokens, 1, 7, values, error))
					return false;
				entity.SpotLight.Color = Vector3(values[0], values[1], values[2]);
				entity.SpotLight.Intensity = values[3];
				entity.SpotLight.Range = values[4];
				entity.SpotLight.InnerAngle = values[5];
				entity.SpotLight.OuterAngle = values[6];
				entity.HasSpotLight = true;
				return true;
			}

			if (keyword == "material-texture")
			{
				float uvScale = 1.0f;
				if (tokens.size() != 3 || !ParseFloat(tokens[2], uvScale))
				{
					error = "material-texture expects a path and a UV scale";
					return false;
				}
				entity.Material.BaseColorTexture = tokens[1];
				entity.Material.UvScale = uvScale;
				entity.HasMaterial = true;
				return true;
			}

			if (keyword == "material-unlit")
			{
				if (tokens.size() != 2 || !ParseFlag(tokens[1], entity.Material.Unlit, error))
				{
					if (error.empty())
						error = "material-unlit expects 0 or 1";
					return false;
				}
				entity.HasMaterial = true;
				return true;
			}

			if (keyword == "script")
			{
				if (tokens.size() != 2)
				{
					error = "script expects a byte count";
					return false;
				}

				std::uint64_t count = 0;
				const char* begin = tokens[1].data();
				const char* end = tokens[1].data() + tokens[1].size();
				const std::from_chars_result result = std::from_chars(begin, end, count);
				if (result.ec != std::errc() || result.ptr != end)
				{
					error = "script byte count is not a number";
					return false;
				}
				if (count > 1024ull * 1024ull)
				{
					error = "script is larger than 1 MiB";
					return false;
				}

				if (!cursor.ReadBytes(static_cast<std::size_t>(count), entity.Script.Source, error))
					return false;
				entity.HasScript = !entity.Script.Source.empty();
				return true;
			}

			error = "Unknown scene keyword " + keyword;
			return false;
		}

		// setting <name> <value...> lines hold SceneSettings fields other than environment and exposure.
		bool ParseSetting(const std::vector<std::string>& tokens, SceneSettings& settings, std::string& error)
		{
			if (tokens.size() < 3)
			{
				error = "setting expects a name and a value";
				return false;
			}

			const std::string& name = tokens[1];
			const auto number = [&](float& value, float minimum)
			{
				if (tokens.size() != 3 || !ParseFloat(tokens[2], value) || value < minimum)
				{
					error = "setting " + name + " expects a number of at least " + FormatFloat(minimum);
					return false;
				}
				return true;
			};
			const auto flag = [&](bool& value)
			{
				if (tokens.size() != 3)
				{
					error = "setting " + name + " expects 0 or 1";
					return false;
				}
				return ParseFlag(tokens[2], value, error);
			};

			if (name == "environment-intensity")
				return number(settings.EnvironmentIntensity, 0.0f);
			if (name == "environment-rotation")
				return number(settings.EnvironmentRotation, -1000.0f);
			if (name == "show-sky")
				return flag(settings.ShowSky);
			if (name == "background")
			{
				float values[3] = {};
				std::vector<std::string> shifted(tokens.begin() + 1, tokens.end());
				if (!ParseFloats(shifted, 1, 3, values, error))
					return false;
				settings.BackgroundColor = Vector3(values[0], values[1], values[2]);
				return true;
			}
			if (name == "shadows")
				return flag(settings.Shadows);
			if (name == "shadow-distance")
				return number(settings.ShadowDistance, 1.0f);
			if (name == "shadow-softness")
				return number(settings.ShadowSoftness, 0.0f);
			if (name == "tonemap")
			{
				if (tokens.size() == 3 && tokens[2] == "aces")
					settings.Tonemap = ToneMapping::Aces;
				else if (tokens.size() == 3 && tokens[2] == "agx")
					settings.Tonemap = ToneMapping::AgX;
				else if (tokens.size() == 3 && tokens[2] == "none")
					settings.Tonemap = ToneMapping::None;
				else
				{
					error = "setting tonemap expects aces, agx, or none";
					return false;
				}
				return true;
			}
			if (name == "bloom")
				return flag(settings.Bloom);
			if (name == "bloom-strength")
				return number(settings.BloomStrength, 0.0f);
			if (name == "ao")
				return flag(settings.AmbientOcclusion);
			if (name == "ao-radius")
				return number(settings.AmbientOcclusionRadius, 0.01f);
			if (name == "ao-intensity")
				return number(settings.AmbientOcclusionIntensity, 0.0f);
			if (name == "antialiasing")
				return flag(settings.AntiAliasing);
			if (name == "vignette")
				return number(settings.Vignette, 0.0f);

			error = "Unknown setting " + name;
			return false;
		}

		bool ParseText(std::string_view text, ParsedScene& parsed, std::string& error)
		{
			if (text.size() >= 3 && static_cast<unsigned char>(text[0]) == 0xEF)
				text.remove_prefix(3);

			Cursor cursor;
			cursor.Text = text;
			bool sawHeader = false;

			while (!cursor.Done())
			{
				std::string_view line;
				if (!cursor.ReadLine(line))
					break;
				if (IsComment(line))
					continue;

				std::vector<std::string> tokens;
				if (!Tokenize(line, tokens, error))
					return false;
				if (tokens.empty())
					continue;

				if (!sawHeader)
				{
					if (tokens.size() != 2 || tokens[0] != "tension-scene" || tokens[1] != "1")
					{
						error = "Scene must start with tension-scene 1";
						return false;
					}
					sawHeader = true;
					continue;
				}

				if (tokens[0] == "gravity")
				{
					float values[3] = {};
					if (!ParseFloats(tokens, 1, 3, values, error))
						return false;
					parsed.Gravity = Vector3(values[0], values[1], values[2]);
					parsed.HasGravity = true;
					continue;
				}

				if (tokens[0] == "environment")
				{
					if (tokens.size() != 2)
					{
						error = "environment expects a path";
						return false;
					}
					parsed.Settings.Environment = tokens[1];
					continue;
				}

				if (tokens[0] == "exposure")
				{
					float exposure = 0.0f;
					if (tokens.size() != 2 || !ParseFloat(tokens[1], exposure) || exposure < 0.0f)
					{
						error = "Exposure must be zero or positive";
						return false;
					}
					parsed.Settings.Exposure = exposure;
					continue;
				}

				if (tokens[0] == "setting")
				{
					if (!ParseSetting(tokens, parsed.Settings, error))
						return false;
					continue;
				}

				if (tokens[0] != "entity")
				{
					error = "Expected entity, gravity, environment, exposure, or setting";
					return false;
				}
				if (tokens.size() != 1)
				{
					error = "entity takes no arguments";
					return false;
				}

				ParsedEntity entity;
				bool closed = false;
				while (!cursor.Done())
				{
					if (!cursor.ReadLine(line))
						break;
					if (IsComment(line))
						continue;

					if (!Tokenize(line, tokens, error))
						return false;
					if (tokens.empty())
						continue;
					if (tokens[0] == "end-entity" && tokens.size() == 1)
					{
						closed = true;
						break;
					}

					if (!ParseEntityLine(entity, tokens, cursor, error))
						return false;
				}

				if (!closed)
				{
					error = "Entity is missing end-entity";
					return false;
				}
				if (entity.Prefab && entity.PrefabName.empty())
				{
					error = "Prefab is missing prefab-name";
					return false;
				}
				parsed.Entities.push_back(std::move(entity));
			}

			if (!sawHeader)
			{
				error = "Scene must start with tension-scene 1";
				return false;
			}
			if (!parsed.HasGravity)
			{
				error = "Scene is missing gravity";
				return false;
			}
			if (parsed.Entities.size() > Scene::MaxEntities)
			{
				error = "Scene entity limit reached";
				return false;
			}

			std::unordered_set<std::string> prefabs;
			for (const ParsedEntity& entity : parsed.Entities)
			{
				if (!entity.Prefab)
					continue;
				if (!prefabs.insert(entity.PrefabName).second)
				{
					error = "Duplicate prefab name";
					return false;
				}
			}

			return true;
		}

		const char* ToneMappingName(ToneMapping tonemap)
		{
			switch (tonemap)
			{
				case ToneMapping::AgX:
					return "agx";
				case ToneMapping::None:
					return "none";
				default:
					return "aces";
			}
		}

		bool ApplyParsed(Scene& scene, const ParsedScene& parsed, std::string& error)
		{
			if (!scene.Clear())
			{
				error = scene.GetLastScriptError().empty() ? "Scene clear failed" : scene.GetLastScriptError();
				return false;
			}

			scene.SetGravity(parsed.Gravity);
			scene.SetSettings(parsed.Settings);
			std::vector<Entity> created;
			created.reserve(parsed.Entities.size());
			for (const ParsedEntity& parsedEntity : parsed.Entities)
			{
				Entity entity;
				if (parsedEntity.Prefab)
					entity = scene.CreatePrefab(parsedEntity.PrefabName);
				else
					entity = scene.CreateEntity(parsedEntity.Tag);

				if (!entity)
				{
					error = "Scene entity limit reached";
					return false;
				}

				scene.SetTag(entity, parsedEntity.Tag);
				scene.SetTranslation(entity, parsedEntity.Translation);
				scene.SetRotationEuler(entity, parsedEntity.Rotation);
				scene.SetScale(entity, parsedEntity.Scale);

				if (parsedEntity.HasRigidBody)
				{
					const RigidBodyComponent& rigid = parsedEntity.RigidBody;
					scene.AddRigidBody(entity, rigid.Type);
					scene.SetMass(entity, rigid.Mass);
					scene.SetLinearDamping(entity, rigid.LinearDamping);
					scene.SetAngularDamping(entity, rigid.AngularDamping);
					scene.SetGravityEnabled(entity, rigid.GravityEnabled);
					scene.SetRotationLocked(entity, rigid.RotationLocked);
				}

				if (parsedEntity.HasBox)
					scene.SetBoxCollider(entity, parsedEntity.Box);
				if (parsedEntity.HasSphere)
					scene.SetSphereCollider(entity, parsedEntity.Sphere);
				if (parsedEntity.HasCapsule)
					scene.SetCapsuleCollider(entity, parsedEntity.Capsule);

				if (parsedEntity.HasRigidBody)
				{
					scene.SetLinearVelocity(entity, parsedEntity.RigidBody.LinearVelocity);
					scene.SetAngularVelocity(entity, parsedEntity.RigidBody.AngularVelocity);
				}

				if (parsedEntity.HasMesh)
					scene.AddComponent(entity, parsedEntity.Mesh);
				if (parsedEntity.HasSound)
					scene.AddComponent(entity, parsedEntity.Sound);
				if (parsedEntity.HasPrimitive)
					scene.AddComponent(entity, parsedEntity.Primitive);
				if (parsedEntity.HasMaterial)
					scene.AddComponent(entity, parsedEntity.Material);
				if (parsedEntity.HasCamera)
					scene.AddComponent(entity, parsedEntity.Camera);
				if (parsedEntity.HasLight)
					scene.AddComponent(entity, parsedEntity.Light);
				if (parsedEntity.HasPointLight)
					scene.AddComponent(entity, parsedEntity.PointLight);
				if (parsedEntity.HasSpotLight)
					scene.AddComponent(entity, parsedEntity.SpotLight);
				if (parsedEntity.HasScript)
				{
					scene.SetScript(entity, parsedEntity.Script.Source);
					if (ScriptComponent* script = scene.TryGetComponent<ScriptComponent>(entity))
						script->Name = parsedEntity.Script.Name;
				}
				created.push_back(entity);
			}

			for (std::size_t index = 0; index < parsed.Entities.size(); ++index)
			{
				const int ordinal = parsed.Entities[index].ParentOrdinal;
				if (ordinal == 0)
					continue;
				if (ordinal > static_cast<int>(created.size()))
				{
					error = "parent is outside the scene";
					return false;
				}
				if (!scene.SetParent(created[index], created[static_cast<std::size_t>(ordinal - 1)]))
				{
					error = "parent would create a cycle";
					return false;
				}
			}

			return true;
		}

	} // namespace

	SceneDocumentResult SceneDocument::Write(const Scene& scene, std::string& text)
	{
		SceneDocumentResult result;
		std::string error;
		if (!RequireFinite(scene.GetGravity(), "Gravity", error))
		{
			result.Error = std::move(error);
			return result;
		}

		const SceneSettings& lighting = scene.GetSettings();
		if (!std::isfinite(lighting.Exposure) || lighting.Exposure < 0.0f)
		{
			result.Error = "Exposure must be zero or positive";
			return result;
		}

		std::string body;
		body += "tension-scene 1\n";
		body += "gravity ";
		body += FormatVector(scene.GetGravity());
		body += "\n";
		body += "exposure ";
		body += FormatFloat(lighting.Exposure);
		body += "\n";
		if (!lighting.Environment.empty())
		{
			body += "environment ";
			body += Quote(lighting.Environment);
			body += "\n";
		}

		// Settings are written only when they differ from the defaults, so a default scene stays short.
		const SceneSettings defaults;
		const auto writeNumber = [&](const char* name, float value, float fallback)
		{
			if (value != fallback && std::isfinite(value))
				body += std::format("setting {} {}\n", name, FormatFloat(value));
		};
		const auto writeFlag = [&](const char* name, bool value, bool fallback)
		{
			if (value != fallback)
				body += std::format("setting {} {}\n", name, value ? 1 : 0);
		};
		writeNumber("environment-intensity", lighting.EnvironmentIntensity, defaults.EnvironmentIntensity);
		writeNumber("environment-rotation", lighting.EnvironmentRotation, defaults.EnvironmentRotation);
		writeFlag("show-sky", lighting.ShowSky, defaults.ShowSky);
		if (lighting.BackgroundColor != defaults.BackgroundColor &&
			RequireFinite(lighting.BackgroundColor, "Background", error))
			body += "setting background " + FormatVector(lighting.BackgroundColor) + "\n";
		writeFlag("shadows", lighting.Shadows, defaults.Shadows);
		writeNumber("shadow-distance", lighting.ShadowDistance, defaults.ShadowDistance);
		writeNumber("shadow-softness", lighting.ShadowSoftness, defaults.ShadowSoftness);
		if (lighting.Tonemap != defaults.Tonemap)
			body += std::format("setting tonemap {}\n", ToneMappingName(lighting.Tonemap));
		writeFlag("bloom", lighting.Bloom, defaults.Bloom);
		writeNumber("bloom-strength", lighting.BloomStrength, defaults.BloomStrength);
		writeFlag("ao", lighting.AmbientOcclusion, defaults.AmbientOcclusion);
		writeNumber("ao-radius", lighting.AmbientOcclusionRadius, defaults.AmbientOcclusionRadius);
		writeNumber("ao-intensity", lighting.AmbientOcclusionIntensity, defaults.AmbientOcclusionIntensity);
		writeFlag("antialiasing", lighting.AntiAliasing, defaults.AntiAliasing);
		writeNumber("vignette", lighting.Vignette, defaults.Vignette);

		const std::vector<Entity> entities = scene.GetEntities();
		for (const Entity entity : entities)
		{
			const TransformComponent* transform = scene.TryGetComponent<TransformComponent>(entity);
			if (transform == nullptr || !RequireFinite(transform->Translation, "Translation", error) ||
				!RequireFinite(transform->GetEulerRadians(), "Rotation", error) ||
				!RequireFinite(transform->Scale, "Scale", error))
			{
				result.Error = error.empty() ? "Entity is missing a transform" : error;
				return result;
			}

			body += "entity\n";
			body += "tag ";
			body += Quote(scene.GetTag(entity));
			body += "\n";
			const Entity parent = scene.GetParent(entity);
			if (parent.IsValid())
			{
				const auto found = std::find(entities.begin(), entities.end(), parent);
				if (found != entities.end())
				{
					const int ordinal = static_cast<int>(std::distance(entities.begin(), found)) + 1;
					body += "parent ";
					body += std::to_string(ordinal);
					body += "\n";
				}
			}
			body += scene.IsPrefab(entity) ? "prefab 1\n" : "prefab 0\n";
			if (scene.IsPrefab(entity))
			{
				body += "prefab-name ";
				body += Quote(scene.GetPrefabName(entity));
				body += "\n";
			}

			body += "translation ";
			body += FormatVector(transform->Translation);
			body += "\nrotation ";
			body += FormatVector(transform->GetEulerRadians());
			body += "\nscale ";
			body += FormatVector(transform->Scale);
			body += "\n";

			if (const RigidBodyComponent* rigid = scene.TryGetComponent<RigidBodyComponent>(entity))
			{
				if (!std::isfinite(rigid->Mass) || !std::isfinite(rigid->LinearDamping) ||
					!std::isfinite(rigid->AngularDamping) || !RequireFinite(rigid->LinearVelocity, "Velocity", error) ||
					!RequireFinite(rigid->AngularVelocity, "Angular velocity", error))
				{
					result.Error = error.empty() ? "Rigid body value is not finite" : error;
					return result;
				}

				body += "rigidbody ";
				body += BodyTypeName(rigid->Type);
				body += " ";
				body += FormatFloat(rigid->Mass);
				body += " ";
				body += FormatFloat(rigid->LinearDamping);
				body += " ";
				body += FormatFloat(rigid->AngularDamping);
				body += rigid->GravityEnabled ? " 1 " : " 0 ";
				body += rigid->RotationLocked ? "1 " : "0 ";
				body += FormatVector(rigid->LinearVelocity);
				body += " ";
				body += FormatVector(rigid->AngularVelocity);
				body += "\n";
			}

			if (const BoxColliderComponent* box = scene.TryGetComponent<BoxColliderComponent>(entity))
			{
				body += "box ";
				body += FormatVector(box->HalfExtents);
				body += " ";
				body += FormatVector(box->Offset);
				body += " ";
				body += FormatFloat(box->Friction);
				body += " ";
				body += FormatFloat(box->Restitution);
				body += box->IsTrigger ? " 1\n" : " 0\n";
			}
			if (const SphereColliderComponent* sphere = scene.TryGetComponent<SphereColliderComponent>(entity))
			{
				body += "sphere ";
				body += FormatFloat(sphere->Radius);
				body += " ";
				body += FormatVector(sphere->Offset);
				body += " ";
				body += FormatFloat(sphere->Friction);
				body += " ";
				body += FormatFloat(sphere->Restitution);
				body += sphere->IsTrigger ? " 1\n" : " 0\n";
			}
			if (const CapsuleColliderComponent* capsule = scene.TryGetComponent<CapsuleColliderComponent>(entity))
			{
				body += "capsule ";
				body += FormatFloat(capsule->Radius);
				body += " ";
				body += FormatFloat(capsule->Height);
				body += " ";
				body += FormatVector(capsule->Offset);
				body += " ";
				body += FormatFloat(capsule->Friction);
				body += " ";
				body += FormatFloat(capsule->Restitution);
				body += capsule->IsTrigger ? " 1\n" : " 0\n";
			}

			if (const PrimitiveComponent* primitive = scene.TryGetComponent<PrimitiveComponent>(entity))
			{
				if (!RequireFinite(primitive->Size, "Primitive size", error))
				{
					result.Error = error;
					return result;
				}
				const char* shapeName = "cube";
				if (primitive->Shape == PrimitiveShape::Sphere)
					shapeName = "sphere";
				else if (primitive->Shape == PrimitiveShape::Plane)
					shapeName = "plane";
				body += "primitive ";
				body += shapeName;
				body += " ";
				body += FormatVector(primitive->Size);
				body += "\n";
			}
			if (const MeshComponent* mesh = scene.TryGetComponent<MeshComponent>(entity))
			{
				if (!mesh->AssetPath.empty())
				{
					body += "mesh ";
					body += Quote(mesh->AssetPath);
					body += "\n";
				}
			}
			if (const SoundComponent* sound = scene.TryGetComponent<SoundComponent>(entity))
			{
				if (!std::isfinite(sound->Volume) || sound->Volume < 0.0f || sound->Volume > 1.0f)
				{
					result.Error = "Sound volume must be from 0 to 1";
					return result;
				}
				if (!sound->AssetPath.empty())
				{
					body += "sound ";
					body += Quote(sound->AssetPath);
					body += " ";
					body += FormatFloat(sound->Volume);
					body += sound->Loop ? " 1 " : " 0 ";
					body += sound->PlayOnStart ? "1\n" : "0\n";
				}
			}
			if (const MaterialComponent* material = scene.TryGetComponent<MaterialComponent>(entity))
			{
				if (!std::isfinite(material->BaseColorFactor.x) || !std::isfinite(material->BaseColorFactor.y) ||
					!std::isfinite(material->BaseColorFactor.z) || !std::isfinite(material->BaseColorFactor.w) ||
					!std::isfinite(material->MetallicFactor) || !std::isfinite(material->RoughnessFactor) ||
					!RequireFinite(material->EmissiveFactor, "Emissive", error))
				{
					result.Error = error.empty() ? "Material value is not finite" : error;
					return result;
				}

				body += "material ";
				body += Quote(material->Name.empty() ? std::string("Material") : material->Name);
				body += " ";
				body += FormatFloat(material->BaseColorFactor.x);
				body += " ";
				body += FormatFloat(material->BaseColorFactor.y);
				body += " ";
				body += FormatFloat(material->BaseColorFactor.z);
				body += " ";
				body += FormatFloat(material->BaseColorFactor.w);
				body += " ";
				body += FormatFloat(material->MetallicFactor);
				body += " ";
				body += FormatFloat(material->RoughnessFactor);
				body += " ";
				body += FormatVector(material->EmissiveFactor);
				body += "\n";
				if (!material->BaseColorTexture.empty())
					body += "material-texture " + Quote(material->BaseColorTexture) + " " +
							FormatFloat(material->UvScale) + "\n";
				if (material->Unlit)
					body += "material-unlit 1\n";
			}
			if (const CameraComponent* camera = scene.TryGetComponent<CameraComponent>(entity))
			{
				if (!std::isfinite(camera->FieldOfView) || !std::isfinite(camera->NearPlane) ||
					!std::isfinite(camera->FarPlane))
				{
					result.Error = "Camera value is not finite";
					return result;
				}
				body += "camera ";
				body += FormatFloat(camera->FieldOfView);
				body += " ";
				body += FormatFloat(camera->NearPlane);
				body += " ";
				body += FormatFloat(camera->FarPlane);
				body += camera->Primary ? " 1\n" : " 0\n";
			}
			if (const DirectionalLightComponent* light = scene.TryGetComponent<DirectionalLightComponent>(entity))
			{
				if (!RequireFinite(light->Color, "Light color", error) || !std::isfinite(light->Intensity))
				{
					result.Error = error.empty() ? "Light value is not finite" : error;
					return result;
				}
				body += "light ";
				body += FormatVector(light->Color);
				body += " ";
				body += FormatFloat(light->Intensity);
				body += light->CastShadows ? " 1\n" : " 0\n";
			}
			if (const PointLightComponent* light = scene.TryGetComponent<PointLightComponent>(entity))
			{
				if (!RequireFinite(light->Color, "Light color", error) || !std::isfinite(light->Intensity) ||
					!std::isfinite(light->Range))
				{
					result.Error = error.empty() ? "Point light value is not finite" : error;
					return result;
				}
				body += "point-light " + FormatVector(light->Color) + " " + FormatFloat(light->Intensity) + " " +
						FormatFloat(light->Range) + "\n";
			}
			if (const SpotLightComponent* light = scene.TryGetComponent<SpotLightComponent>(entity))
			{
				if (!RequireFinite(light->Color, "Light color", error) || !std::isfinite(light->Intensity) ||
					!std::isfinite(light->Range) || !std::isfinite(light->InnerAngle) ||
					!std::isfinite(light->OuterAngle))
				{
					result.Error = error.empty() ? "Spot light value is not finite" : error;
					return result;
				}
				body += "spot-light " + FormatVector(light->Color) + " " + FormatFloat(light->Intensity) + " " +
						FormatFloat(light->Range) + " " + FormatFloat(light->InnerAngle) + " " +
						FormatFloat(light->OuterAngle) + "\n";
			}
			if (const ScriptComponent* script = scene.TryGetComponent<ScriptComponent>(entity))
			{
				if (!script->Source.empty())
				{
					if (!script->Name.empty())
						body += "script-name " + Quote(script->Name) + "\n";
					body += "script ";
					body += std::to_string(script->Source.size());
					body += "\n";
					body += script->Source;
					body += "\n";
				}
			}

			body += "end-entity\n";
		}

		text = std::move(body);
		result.Ok = true;
		return result;
	}

	bool SceneDocument::ApplySetting(const std::vector<std::string>& tokens, SceneSettings& settings,
									 std::string& error)
	{
		return ParseSetting(tokens, settings, error);
	}

	SceneDocumentResult SceneDocument::Read(Scene& scene, std::string_view text)
	{
		SceneDocumentResult result;
		ParsedScene parsed;
		if (!ParseText(text, parsed, result.Error))
			return result;
		if (!ApplyParsed(scene, parsed, result.Error))
			return result;
		result.Ok = true;
		return result;
	}

	SceneDocumentResult SceneDocument::Save(const Scene& scene, const std::filesystem::path& path)
	{
		std::string text;
		SceneDocumentResult result = Write(scene, text);
		if (!result.Ok)
			return result;

		std::error_code filesystemError;
		if (path.has_parent_path())
			std::filesystem::create_directories(path.parent_path(), filesystemError);
		if (filesystemError)
		{
			result.Ok = false;
			result.Error = filesystemError.message();
			return result;
		}

		std::ofstream file(path, std::ios::binary | std::ios::trunc);
		if (!file)
		{
			result.Ok = false;
			result.Error = "Scene file could not be opened for writing";
			return result;
		}

		file.write(text.data(), static_cast<std::streamsize>(text.size()));
		if (!file)
		{
			result.Ok = false;
			result.Error = "Scene file could not be written";
			return result;
		}

		return result;
	}

	SceneDocumentResult SceneDocument::Load(Scene& scene, const std::filesystem::path& path)
	{
		std::ifstream file(path, std::ios::binary);
		if (!file)
		{
			SceneDocumentResult result;
			result.Error = "Scene file could not be opened";
			return result;
		}

		std::ostringstream buffer;
		buffer << file.rdbuf();
		if (!file && !file.eof())
		{
			SceneDocumentResult result;
			result.Error = "Scene file could not be read";
			return result;
		}

		return Read(scene, buffer.str());
	}

} // namespace Tension
