#include "EditorCommands.h"

#include "EditorSession.h"

#include "Tension/Core/QuotedText.h"
#include "Tension/Scene/SceneDocument.h"

#include <charconv>
#include <cmath>
#include <format>
#include <fstream>
#include <optional>
#include <sstream>
#include <utility>

namespace Tension::Editor
{

	namespace
	{

		struct Step
		{
			bool Ok = true;
			std::string Error;
			std::string Output = "ok";
		};

		Step Failed(std::string error)
		{
			Step step;
			step.Ok = false;
			step.Error = std::move(error);
			return step;
		}

		Step Done(std::string output = "ok")
		{
			Step step;
			step.Output = std::move(output);
			return step;
		}

		bool ParseFloat(std::string_view text, float& value)
		{
			const std::from_chars_result result = std::from_chars(text.data(), text.data() + text.size(), value);
			return result.ec == std::errc() && result.ptr == text.data() + text.size() && std::isfinite(value);
		}

		bool ParseFloats(const std::vector<std::string>& tokens, std::size_t first, std::size_t count, float* values,
						 std::string& error)
		{
			if (tokens.size() != first + count)
			{
				error = tokens[0] + " has the wrong number of arguments";
				return false;
			}

			for (std::size_t index = 0; index < count; ++index)
			{
				if (!ParseFloat(tokens[first + index], values[index]))
				{
					error = tokens[0] + " expected a number";
					return false;
				}
			}

			return true;
		}

		bool ParseFlag(std::string_view text, bool& value)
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

		std::filesystem::path ResolvePath(const EditorSession& session, const std::filesystem::path& base,
										  const std::string& text, bool mustExist)
		{
			const std::filesystem::path raw(text);
			std::error_code error;
			if (raw.is_absolute())
			{
				if (!mustExist || std::filesystem::exists(raw, error))
					return raw;
				return {};
			}

			const std::filesystem::path fromBase = base.empty() ? raw : base / raw;
			if (std::filesystem::exists(fromBase, error))
				return fromBase;

			const std::filesystem::path fromRoot = session.ResolveAsset(raw);
			if (!fromRoot.empty())
				return fromRoot;

			if (!mustExist)
				return fromBase;
			return {};
		}

		std::string EntityId(Entity entity)
		{
			return std::format("{} {}", entity.Index, entity.Generation);
		}

		std::string FormatVector(Vector3 value)
		{
			return std::format("{:.9g} {:.9g} {:.9g}", value.x, value.y, value.z);
		}

		Step Require(bool ok, const EditorSession& session)
		{
			if (!ok)
				return Failed(session.GetLastError().empty() ? "Command failed" : session.GetLastError());
			return Done();
		}

		Step Dispatch(EditorSession& session, const std::vector<std::string>& tokens,
					  const std::filesystem::path& baseDirectory, const CommandHost* host)
		{
			const std::string& command = tokens[0];

			if (command == "create-point-light" || command == "create-spot-light")
			{
				if (tokens.size() != 1)
					return Failed(command + " takes no arguments");
				const Entity entity =
					command == "create-point-light" ? session.CreatePointLight() : session.CreateSpotLight();
				if (!entity)
					return Failed(session.GetLastError());
				return Done("ok " + EntityId(entity));
			}

			if (command == "set-light")
			{
				if (tokens.size() != 5 && tokens.size() != 6)
					return Failed("set-light expects r g b intensity and an optional shadow flag");
				float values[4] = {};
				std::string error;
				const std::vector<std::string> numbers(tokens.begin(), tokens.begin() + 5);
				if (!ParseFloats(numbers, 1, 4, values, error))
					return Failed(std::move(error));
				DirectionalLightComponent light;
				light.Color = Vector3(values[0], values[1], values[2]);
				light.Intensity = values[3];
				if (tokens.size() == 6 && !ParseFlag(tokens[5], light.CastShadows))
					return Failed("set-light shadow flag must be 0 or 1");
				return Require(session.SetLight(light), session);
			}

			if (command == "set-point-light")
			{
				float values[5] = {};
				std::string error;
				if (!ParseFloats(tokens, 1, 5, values, error))
					return Failed(std::move(error));
				PointLightComponent light;
				light.Color = Vector3(values[0], values[1], values[2]);
				light.Intensity = values[3];
				light.Range = values[4];
				return Require(session.SetPointLight(light), session);
			}

			if (command == "set-spot-light")
			{
				float values[7] = {};
				std::string error;
				if (!ParseFloats(tokens, 1, 7, values, error))
					return Failed(std::move(error));
				SpotLightComponent light;
				light.Color = Vector3(values[0], values[1], values[2]);
				light.Intensity = values[3];
				light.Range = values[4];
				light.InnerAngle = glm::radians(values[5]);
				light.OuterAngle = glm::radians(values[6]);
				return Require(session.SetSpotLight(light), session);
			}

			if (command == "set-camera")
			{
				if (tokens.size() != 5)
					return Failed("set-camera expects field of view in degrees, near, far, and primary");
				float values[3] = {};
				std::string error;
				const std::vector<std::string> numbers(tokens.begin(), tokens.begin() + 4);
				if (!ParseFloats(numbers, 1, 3, values, error))
					return Failed(std::move(error));
				CameraComponent camera;
				camera.FieldOfView = glm::radians(values[0]);
				camera.NearPlane = values[1];
				camera.FarPlane = values[2];
				if (!ParseFlag(tokens[4], camera.Primary))
					return Failed("set-camera primary must be 0 or 1");
				return Require(session.SetCamera(camera), session);
			}

			if (command == "set-material-texture")
			{
				if (tokens.size() != 2 && tokens.size() != 3)
					return Failed("set-material-texture expects a path and an optional UV scale");
				const MaterialComponent* existing =
					session.GetScene().TryGetComponent<MaterialComponent>(session.GetSelection());
				MaterialComponent material = existing != nullptr ? *existing : MaterialComponent{};
				material.BaseColorTexture = tokens[1];
				if (tokens.size() == 3 && !ParseFloat(tokens[2], material.UvScale))
					return Failed("set-material-texture UV scale must be a number");
				return Require(session.SetMaterial(material), session);
			}

			if (command == "set-unlit")
			{
				if (tokens.size() != 2)
					return Failed("set-unlit expects 0 or 1");
				const MaterialComponent* existing =
					session.GetScene().TryGetComponent<MaterialComponent>(session.GetSelection());
				MaterialComponent material = existing != nullptr ? *existing : MaterialComponent{};
				if (!ParseFlag(tokens[1], material.Unlit))
					return Failed("set-unlit expects 0 or 1");
				return Require(session.SetMaterial(material), session);
			}

			if (command == "remove-component")
			{
				if (tokens.size() != 2)
					return Failed("remove-component expects a component name");
				return Require(session.RemoveComponentByName(tokens[1]), session);
			}

			if (command == "setting")
			{
				SceneSettings settings = session.GetScene().GetSettings();
				std::string error;
				if (!SceneDocument::ApplySetting(tokens, settings, error))
					return Failed(std::move(error));
				return Require(session.SetSettings(settings), session);
			}

			if (command == "pick")
			{
				float values[2] = {};
				std::string error;
				if (!ParseFloats(tokens, 1, 2, values, error))
					return Failed(std::move(error));
				if (!session.PickAt(values[0], values[1]))
					return Done("ok none");
				return Done("ok " + session.GetScene().GetTag(session.GetSelection()));
			}

			if (command == "viewport-size")
			{
				float values[2] = {};
				std::string error;
				if (!ParseFloats(tokens, 1, 2, values, error))
					return Failed(std::move(error));
				if (values[0] < 1.0f || values[1] < 1.0f)
					return Failed("viewport-size must be at least 1 x 1");
				session.SetViewportSize(static_cast<std::uint32_t>(values[0]), static_cast<std::uint32_t>(values[1]));
				return Done();
			}

			if (command == "look-from")
			{
				float values[6] = {};
				std::string error;
				if (!ParseFloats(tokens, 1, 6, values, error))
					return Failed(std::move(error));
				session.GetViewport().LookFrom(Vector3(values[0], values[1], values[2]),
											   Vector3(values[3], values[4], values[5]));
				return Done();
			}

			if (command == "frame")
				return tokens.size() == 1 ? Require(session.FrameSelection(), session)
										  : Failed("frame takes no arguments");

			if (command == "pause" || command == "resume")
			{
				if (!session.IsPlaying())
					return Failed("The editor is not in play");
				session.SetPaused(command == "pause");
				return Done();
			}

			if (command == "reload-scripts")
				return Done(std::format("ok {}", session.ReloadScriptFiles()));

			if (command == "list")
			{
				std::string output = "ok";
				for (const Entity entity : session.GetScene().GetEntities())
				{
					output += session.GetScene().IsPrefab(entity) ? " [prefab]" : " ";
					output += Quote(session.GetScene().IsPrefab(entity) ? session.GetScene().GetPrefabName(entity)
																		: session.GetScene().GetTag(entity));
				}
				return Done(std::move(output));
			}

			if (command == "dump")
			{
				std::string text;
				const SceneDocumentResult written = SceneDocument::Write(session.GetScene(), text);
				if (!written.Ok)
					return Failed(written.Error);
				return Done("ok\n" + text);
			}

			if (command == "screenshot")
			{
				if (tokens.size() != 2 && tokens.size() != 4)
					return Failed("screenshot expects a path and an optional width and height");
				if (host == nullptr || !host->Screenshot)
					return Failed(
						"screenshot needs a GPU. Run without --headless, or check the log for the Vulkan error");
				std::uint32_t width = 1280;
				std::uint32_t height = 720;
				if (tokens.size() == 4)
				{
					float size[2] = {};
					std::string error;
					const std::vector<std::string> numbers{tokens[0], tokens[2], tokens[3]};
					if (!ParseFloats(numbers, 1, 2, size, error) || size[0] < 1.0f || size[1] < 1.0f)
						return Failed("screenshot width and height must be positive numbers");
					width = static_cast<std::uint32_t>(size[0]);
					height = static_cast<std::uint32_t>(size[1]);
				}
				const std::filesystem::path path = ResolvePath(session, baseDirectory, tokens[1], false);
				std::string error;
				if (!host->Screenshot(path, width, height, error))
					return Failed(error.empty() ? "Screenshot failed" : error);
				return Done("ok " + path.generic_string());
			}
			if (command == "create-shape")
			{
				if (tokens.size() != 2)
					return Failed("create-shape expects cube, sphere, or plane");
				PrimitiveShape shape = PrimitiveShape::Cube;
				if (tokens[1] == "sphere")
					shape = PrimitiveShape::Sphere;
				else if (tokens[1] == "plane")
					shape = PrimitiveShape::Plane;
				else if (tokens[1] != "cube")
					return Failed("create-shape expects cube, sphere, or plane");
				const Entity entity = session.CreateShape(shape);
				if (!entity)
					return Failed(session.GetLastError());
				return Done("ok " + Quote(session.GetScene().GetTag(entity)));
			}

			if (command == "set-shape")
			{
				if (tokens.size() != 2 && tokens.size() != 5)
					return Failed("set-shape expects cube, sphere, or plane and an optional size x y z");
				PrimitiveComponent primitive;
				if (tokens[1] == "sphere")
					primitive.Shape = PrimitiveShape::Sphere;
				else if (tokens[1] == "plane")
					primitive.Shape = PrimitiveShape::Plane;
				else if (tokens[1] != "cube")
					return Failed("set-shape expects cube, sphere, or plane");
				if (tokens.size() == 5)
				{
					float size[3] = {};
					std::string error;
					const std::vector<std::string> numbers{tokens[0], tokens[2], tokens[3], tokens[4]};
					if (!ParseFloats(numbers, 1, 3, size, error))
						return Failed(std::move(error));
					primitive.Size = Vector3(size[0], size[1], size[2]);
				}
				return Require(session.SetPrimitive(primitive), session);
			}

			if (command == "create-camera" || command == "create-light")
			{
				if (tokens.size() != 1)
					return Failed(command + " takes no arguments");
				const Entity entity = command == "create-camera" ? session.CreateCamera() : session.CreateLight();
				if (!entity)
					return Failed(session.GetLastError());
				return Done("ok " + Quote(session.GetScene().GetTag(entity)));
			}

			if (command == "create")
			{
				if (tokens.size() > 2)
					return Failed("create expects a tag");
				const Entity entity = session.CreateEntity(tokens.size() == 2 ? tokens[1] : "Entity");
				if (!entity)
					return Failed(session.GetLastError());
				return Done("ok " + EntityId(entity));
			}

			if (command == "create-prefab")
			{
				if (tokens.size() != 2)
					return Failed("create-prefab expects a name");
				const Entity entity = session.CreatePrefab(tokens[1]);
				if (!entity)
					return Failed(session.GetLastError());
				return Done("ok " + EntityId(entity));
			}

			if (command == "set-parent")
			{
				if (tokens.size() != 2)
					return Failed("set-parent expects a tag or none");
				if (!session.GetScene().IsAlive(session.GetSelection()))
					return Failed("No entity is selected");
				Entity parent;
				if (tokens[1] != "none")
				{
					parent = session.GetScene().FindEntity(tokens[1]);
					if (!parent)
						return Failed("No entity with that tag");
				}
				return Require(session.SetParent(session.GetSelection(), parent), session);
			}

			if (command == "select")
			{
				if (tokens.size() != 2)
					return Failed("select expects a tag");
				if (!session.SelectByTag(tokens[1]))
					return Failed(session.GetLastError());
				return Done("ok " + EntityId(session.GetSelection()));
			}

			if (command == "select-prefab")
			{
				if (tokens.size() != 2)
					return Failed("select-prefab expects a name");
				if (!session.SelectPrefab(tokens[1]))
					return Failed(session.GetLastError());
				return Done("ok " + EntityId(session.GetSelection()));
			}

			if (command == "duplicate")
			{
				if (tokens.size() != 1)
					return Failed("duplicate takes no arguments");
				const Entity entity = session.DuplicateSelection();
				if (!entity)
					return Failed(session.GetLastError());
				const std::string name = session.GetScene().IsPrefab(entity) ? session.GetScene().GetPrefabName(entity)
																			 : session.GetScene().GetTag(entity);
				return Done("ok " + Quote(name));
			}

			if (command == "undo")
			{
				if (tokens.size() != 1)
					return Failed("undo takes no arguments");
				return Require(session.Undo(), session);
			}

			if (command == "redo")
			{
				if (tokens.size() != 1)
					return Failed("redo takes no arguments");
				return Require(session.Redo(), session);
			}

			if (command == "destroy")
			{
				if (tokens.size() != 1)
					return Failed("destroy takes no arguments");
				return Require(session.DestroySelection(), session);
			}

			if (command == "set-tag")
			{
				if (tokens.size() != 2)
					return Failed("set-tag expects a tag");
				return Require(session.SetTag(tokens[1]), session);
			}

			if (command == "set-position" || command == "set-rotation" || command == "set-scale")
			{
				float values[3] = {};
				std::string error;
				if (!ParseFloats(tokens, 1, 3, values, error))
					return Failed(std::move(error));
				const Vector3 vector(values[0], values[1], values[2]);
				if (command == "set-position")
					return Require(session.SetTranslation(vector), session);
				if (command == "set-rotation")
					return Require(session.SetRotationEuler(vector), session);
				return Require(session.SetScale(vector), session);
			}

			if (command == "set-transform")
			{
				float values[9] = {};
				std::string error;
				if (!ParseFloats(tokens, 1, 9, values, error))
					return Failed(std::move(error));
				return Require(session.SetTransform(Vector3(values[0], values[1], values[2]),
													Vector3(values[3], values[4], values[5]),
													Vector3(values[6], values[7], values[8])),
							   session);
			}

			if (command == "add-rigidbody")
			{
				if (tokens.size() != 2)
					return Failed("add-rigidbody expects static, kinematic, or dynamic");
				const std::optional<BodyType> type = ParseBodyType(tokens[1]);
				if (!type.has_value())
					return Failed("Unknown rigid body type");
				return Require(session.AddRigidBody(*type), session);
			}

			if (command == "set-mass")
			{
				float mass = 0.0f;
				std::string error;
				if (!ParseFloats(tokens, 1, 1, &mass, error))
					return Failed(std::move(error));
				return Require(session.SetMass(mass), session);
			}

			if (command == "set-damping")
			{
				float values[2] = {};
				std::string error;
				if (!ParseFloats(tokens, 1, 2, values, error))
					return Failed(std::move(error));
				return Require(session.SetDamping(values[0], values[1]), session);
			}

			if (command == "set-gravity-enabled" || command == "set-rotation-locked" || command == "set-trigger")
			{
				if (tokens.size() != 2)
					return Failed(command + " expects 0 or 1");
				bool enabled = false;
				if (!ParseFlag(tokens[1], enabled))
					return Failed(command + " expects 0 or 1");
				if (command == "set-gravity-enabled")
					return Require(session.SetGravityEnabled(enabled), session);
				if (command == "set-rotation-locked")
					return Require(session.SetRotationLocked(enabled), session);
				return Require(session.SetTrigger(enabled), session);
			}

			if (command == "set-linear-velocity" || command == "set-angular-velocity")
			{
				float values[3] = {};
				std::string error;
				if (!ParseFloats(tokens, 1, 3, values, error))
					return Failed(std::move(error));
				const Vector3 vector(values[0], values[1], values[2]);
				if (command == "set-linear-velocity")
					return Require(session.SetLinearVelocity(vector), session);
				return Require(session.SetAngularVelocity(vector), session);
			}

			if (command == "set-box")
			{
				if (tokens.size() != 4 && tokens.size() != 7)
					return Failed("set-box expects half extents and an optional offset");
				float values[6] = {};
				const std::size_t count = tokens.size() - 1;
				std::string error;
				if (!ParseFloats(tokens, 1, count, values, error))
					return Failed(std::move(error));
				BoxColliderComponent box;
				box.HalfExtents = Vector3(values[0], values[1], values[2]);
				if (count == 6)
					box.Offset = Vector3(values[3], values[4], values[5]);
				return Require(session.SetBoxCollider(box), session);
			}

			if (command == "set-sphere")
			{
				float radius = 0.0f;
				std::string error;
				if (!ParseFloats(tokens, 1, 1, &radius, error))
					return Failed(std::move(error));
				SphereColliderComponent sphere;
				sphere.Radius = radius;
				return Require(session.SetSphereCollider(sphere), session);
			}

			if (command == "set-capsule")
			{
				float values[2] = {};
				std::string error;
				if (!ParseFloats(tokens, 1, 2, values, error))
					return Failed(std::move(error));
				CapsuleColliderComponent capsule;
				capsule.Radius = values[0];
				capsule.Height = values[1];
				return Require(session.SetCapsuleCollider(capsule), session);
			}

			if (command == "set-friction" || command == "set-restitution")
			{
				float value = 0.0f;
				std::string error;
				if (!ParseFloats(tokens, 1, 1, &value, error))
					return Failed(std::move(error));
				if (command == "set-friction")
					return Require(session.SetFriction(value), session);
				return Require(session.SetRestitution(value), session);
			}

			if (command == "remove-rigidbody")
				return tokens.size() == 1 ? Require(session.RemoveRigidBody(), session)
										  : Failed("remove-rigidbody takes no arguments");
			if (command == "remove-colliders")
				return tokens.size() == 1 ? Require(session.RemoveColliders(), session)
										  : Failed("remove-colliders takes no arguments");
			if (command == "remove-script")
				return tokens.size() == 1 ? Require(session.RemoveScript(), session)
										  : Failed("remove-script takes no arguments");
			if (command == "remove-mesh")
				return tokens.size() == 1 ? Require(session.RemoveMesh(), session)
										  : Failed("remove-mesh takes no arguments");
			if (command == "remove-material")
				return tokens.size() == 1 ? Require(session.RemoveMaterial(), session)
										  : Failed("remove-material takes no arguments");

			if (command == "set-script-file")
			{
				if (tokens.size() != 2)
					return Failed("set-script-file expects a path");
				const std::filesystem::path path = ResolvePath(session, baseDirectory, tokens[1], true);
				if (path.empty())
					return Failed("Script file is missing");
				return Require(session.SetScriptFile(path), session);
			}

			if (command == "assign")
			{
				if (tokens.size() != 2)
					return Failed("assign expects a path");
				const std::filesystem::path path = ResolvePath(session, baseDirectory, tokens[1], true);
				if (path.empty())
					return Failed("Asset file is missing");
				return Require(session.AssignAsset(path), session);
			}

			if (command == "place-mesh" || command == "place-script")
			{
				if (tokens.size() != 2)
					return Failed(command + " expects a path");
				const std::filesystem::path path = ResolvePath(session, baseDirectory, tokens[1], true);
				if (path.empty())
					return Failed(command == "place-mesh" ? "Mesh file is missing" : "Script file is missing");
				const Entity entity = command == "place-mesh" ? session.PlaceMesh(path) : session.PlaceScript(path);
				if (!entity)
					return Failed(session.GetLastError());
				return Done("ok " + Quote(session.GetScene().GetTag(entity)));
			}

			if (command == "set-mesh")
			{
				if (tokens.size() != 2)
					return Failed("set-mesh expects a path");
				const std::filesystem::path resolved = ResolvePath(session, baseDirectory, tokens[1], true);
				if (resolved.empty())
					return Failed("Mesh file is missing");
				const std::string stored = session.ResolveAsset(tokens[1]).empty() ? resolved.string() : tokens[1];
				return Require(session.SetMesh(stored), session);
			}

			if (command == "set-material")
			{
				if (tokens.size() != 8 && tokens.size() != 11)
					return Failed("set-material expects a name, color, metallic, roughness, and optional emissive");
				float values[9] = {};
				const std::size_t count = tokens.size() - 2;
				std::string error;
				if (!ParseFloats(tokens, 2, count, values, error))
					return Failed(std::move(error));
				MaterialComponent material;
				material.Name = tokens[1];
				material.BaseColorFactor = Vector4(values[0], values[1], values[2], values[3]);
				material.MetallicFactor = values[4];
				material.RoughnessFactor = values[5];
				if (count == 9)
					material.EmissiveFactor = Vector3(values[6], values[7], values[8]);
				return Require(session.SetMaterial(material), session);
			}

			if (command == "set-gravity")
			{
				float values[3] = {};
				std::string error;
				if (!ParseFloats(tokens, 1, 3, values, error))
					return Failed(std::move(error));
				return Require(session.SetGravity(Vector3(values[0], values[1], values[2])), session);
			}

			if (command == "set-environment")
			{
				if (tokens.size() != 2)
					return Failed("set-environment expects a path");
				return Require(session.SetEnvironment(tokens[1]), session);
			}

			if (command == "set-exposure")
			{
				float exposure = 0.0f;
				std::string error;
				if (!ParseFloats(tokens, 1, 1, &exposure, error))
					return Failed(std::move(error));
				return Require(session.SetExposure(exposure), session);
			}

			if (command == "set-sound")
			{
				if (tokens.size() != 2)
					return Failed("set-sound expects a path");
				Tension::SoundComponent sound;
				sound.AssetPath = tokens[1];
				return Require(session.SetSound(std::move(sound)), session);
			}

			if (command == "save" || command == "load")
			{
				if (tokens.size() != 2)
					return Failed(command + " expects a path");
				const std::filesystem::path path = ResolvePath(session, baseDirectory, tokens[1], command == "load");
				if (path.empty())
					return Failed("Scene file is missing");
				if (command == "save")
					return Require(session.Save(path), session);
				return Require(session.Load(path), session);
			}

			if (command == "play")
				return tokens.size() == 1 ? Require(session.EnterPlay(), session) : Failed("play takes no arguments");
			if (command == "stop")
				return tokens.size() == 1 ? Require(session.StopPlay(), session) : Failed("stop takes no arguments");

			if (command == "tick")
			{
				float seconds = 0.0f;
				std::string error;
				if (!ParseFloats(tokens, 1, 1, &seconds, error))
					return Failed(std::move(error));
				return Require(session.StepPlay(seconds), session);
			}

			if (command == "export")
			{
				if (tokens.size() != 3 && tokens.size() != 4)
					return Failed("export expects an output directory, a runtime executable, and an optional title");
				const std::filesystem::path directory = ResolvePath(session, baseDirectory, tokens[1], false);
				const std::filesystem::path runtime = ResolvePath(session, baseDirectory, tokens[2], true);
				if (runtime.empty())
					return Failed("Runtime executable is missing");
				GameConfig config;
				if (tokens.size() == 4)
					config.Title = tokens[3];
				return Require(session.ExportRuntime(directory, runtime, config), session);
			}

			if (command == "get-position" || command == "get-rotation" || command == "get-scale")
			{
				if (tokens.size() != 1)
					return Failed(command + " takes no arguments");
				if (!session.GetScene().IsAlive(session.GetSelection()))
					return Failed("No entity is selected");
				const Entity entity = session.GetSelection();
				if (command == "get-position")
					return Done("ok " + FormatVector(session.GetScene().GetTranslation(entity)));
				if (command == "get-rotation")
					return Done("ok " + FormatVector(session.GetScene().GetRotationEuler(entity)));
				return Done("ok " + FormatVector(session.GetScene().GetScale(entity)));
			}

			if (command == "get-tag")
			{
				if (tokens.size() != 1)
					return Failed("get-tag takes no arguments");
				if (!session.GetScene().IsAlive(session.GetSelection()))
					return Failed("No entity is selected");
				return Done("ok " + Quote(session.GetScene().GetTag(session.GetSelection())));
			}

			if (command == "get-mesh")
			{
				if (tokens.size() != 1)
					return Failed("get-mesh takes no arguments");
				const MeshComponent* mesh = session.GetScene().TryGetComponent<MeshComponent>(session.GetSelection());
				if (mesh == nullptr)
					return Done("ok");
				return Done("ok " + Quote(mesh->AssetPath));
			}

			if (command == "get-material")
			{
				if (tokens.size() != 1)
					return Failed("get-material takes no arguments");
				const MaterialComponent* material =
					session.GetScene().TryGetComponent<MaterialComponent>(session.GetSelection());
				if (material == nullptr)
					return Failed("Entity has no material");
				return Done(std::format("ok {} {:.9g} {:.9g} {:.9g} {:.9g} {:.9g} {:.9g} {:.9g} {:.9g} {:.9g}",
										Quote(material->Name), material->BaseColorFactor.x, material->BaseColorFactor.y,
										material->BaseColorFactor.z, material->BaseColorFactor.w,
										material->MetallicFactor, material->RoughnessFactor, material->EmissiveFactor.x,
										material->EmissiveFactor.y, material->EmissiveFactor.z));
			}

			return Failed("Unknown command " + command);
		}

		bool IsIgnored(std::string_view line)
		{
			std::size_t index = 0;
			while (index < line.size() && (line[index] == ' ' || line[index] == '\t' || line[index] == '\r'))
				++index;
			return index >= line.size() || line[index] == '#';
		}

	} // namespace

	CommandResult ExecuteCommands(EditorSession& session, std::string_view text,
								  const std::filesystem::path& baseDirectory, const CommandHost* host)
	{
		CommandResult result;
		std::size_t index = 0;
		while (index < text.size())
		{
			const std::size_t start = index;
			while (index < text.size() && text[index] != '\n')
				++index;
			std::string_view line = text.substr(start, index - start);
			if (index < text.size() && text[index] == '\n')
				++index;
			if (!line.empty() && line.back() == '\r')
				line.remove_suffix(1);
			if (IsIgnored(line))
				continue;

			std::vector<std::string> tokens;
			std::string error;
			if (!Tokenize(line, tokens, error))
			{
				result.Error = std::move(error);
				return result;
			}
			if (tokens.empty())
				continue;

			const Step step = Dispatch(session, tokens, baseDirectory, host);
			if (!step.Ok)
			{
				result.Error = step.Error;
				return result;
			}
			result.Output.push_back(step.Output);
		}

		result.Ok = true;
		return result;
	}

	CommandResult ExecuteCommandFile(EditorSession& session, const std::filesystem::path& path, const CommandHost* host)
	{
		std::ifstream file(path, std::ios::binary);
		if (!file)
		{
			CommandResult result;
			result.Error = "Command file could not be opened";
			return result;
		}

		std::ostringstream buffer;
		buffer << file.rdbuf();
		return ExecuteCommands(session, buffer.str(), path.parent_path(), host);
	}

} // namespace Tension::Editor
