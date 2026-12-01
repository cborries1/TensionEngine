#include "EditorInterface.h"

#include "EditorTheme.h"

#include "Tension/Core/Log.h"
#include "Tension/ImGui/ImGuiLayer.h"
#include "Tension/Scene/SceneView.h"

#include <imgui_internal.h>
#include <imgui_stdlib.h>
#include <portable-file-dialogs.h>

#include <algorithm>
#include <cctype>
#include <fstream>

namespace Tension::Editor
{

	namespace
	{

		const char* const kScriptTemplate =
			R"lua(-- OnCreate runs once when play starts (or when the entity is spawned).
-- OnUpdate runs every frame. dt is the frame time in seconds.
-- The global 'entity' is the entity this script is attached to.
-- See docs/ScriptingAPI.md for every Tension function.

function OnCreate()
end

function OnUpdate(dt)
end
)lua";

		std::string Lower(std::string text)
		{
			std::transform(text.begin(), text.end(), text.begin(),
						   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
			return text;
		}

		bool WriteText(const std::filesystem::path& path, std::string_view text)
		{
			std::ofstream file(path, std::ios::binary);
			if (!file)
				return false;
			file.write(text.data(), static_cast<std::streamsize>(text.size()));
			return static_cast<bool>(file);
		}

		std::filesystem::path UniquePath(const std::filesystem::path& directory, const std::string& stem,
										 const std::string& extension)
		{
			std::error_code error;
			std::filesystem::path candidate = directory / (stem + extension);
			for (int index = 2; std::filesystem::exists(candidate, error) && index < 1000; ++index)
				candidate = directory / (stem + " " + std::to_string(index) + extension);
			return candidate;
		}

		void EntityIcon(const Scene& scene, Entity entity, IconShape& shape, ImU32& color)
		{
			if (scene.HasComponent<DirectionalLightComponent>(entity))
			{
				shape = IconShape::Sun;
				color = Theme::Light;
			}
			else if (scene.HasComponent<PointLightComponent>(entity))
			{
				shape = IconShape::Bulb;
				color = Theme::Light;
			}
			else if (scene.HasComponent<SpotLightComponent>(entity))
			{
				shape = IconShape::Spot;
				color = Theme::Light;
			}
			else if (scene.HasComponent<CameraComponent>(entity))
			{
				shape = IconShape::Camera;
				color = Theme::CameraIcon;
			}
			else if (scene.HasComponent<MeshComponent>(entity) || scene.HasComponent<PrimitiveComponent>(entity))
			{
				shape = IconShape::Cube;
				color = Theme::MeshFile;
			}
			else if (scene.HasComponent<SoundComponent>(entity))
			{
				shape = IconShape::Sound;
				color = Theme::SoundFile;
			}
			else if (scene.HasComponent<ScriptComponent>(entity))
			{
				shape = IconShape::Script;
				color = Theme::ScriptFile;
			}
			else
			{
				shape = IconShape::Empty;
				color = Theme::TextMuted;
			}
		}

		// A collapsing component header with a menu button. Sets remove when the user chose Remove.
		bool ComponentHeader(const char* label, IconShape icon, ImU32 color, bool removable, bool& remove)
		{
			ImGui::PushID(label);
			const ImGuiTreeNodeFlags flags = ImGuiTreeNodeFlags_DefaultOpen | ImGuiTreeNodeFlags_Framed |
											 ImGuiTreeNodeFlags_SpanAvailWidth | ImGuiTreeNodeFlags_AllowOverlap |
											 ImGuiTreeNodeFlags_FramePadding;
			const float right = ImGui::GetCursorPosX() + ImGui::GetContentRegionAvail().x;
			ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(6.0f, 5.0f));
			const bool open = ImGui::TreeNodeEx("##header", flags, "%s", "");
			ImGui::PopStyleVar();

			// Icon and label are drawn over the header so the arrow keeps its place.
			const ImVec2 min = ImGui::GetItemRectMin();
			const ImVec2 max = ImGui::GetItemRectMax();
			const float height = max.y - min.y;
			const float arrow = ImGui::GetFontSize() + ImGui::GetStyle().FramePadding.x * 2.0f;
			DrawIcon(ImGui::GetWindowDrawList(), icon, ImVec2(min.x + arrow + height * 0.3f, (min.y + max.y) * 0.5f),
					 height * 0.55f, color);
			ImGui::GetWindowDrawList()->AddText(
				ImVec2(min.x + arrow + height * 0.8f, min.y + (height - ImGui::GetFontSize()) * 0.5f),
				ImGui::GetColorU32(ImGuiCol_Text), label);

			if (removable)
			{
				const float button = height - 4.0f;
				ImGui::SameLine(right - button);
				ImGui::PushStyleColor(ImGuiCol_Button, IM_COL32(0, 0, 0, 0));
				if (ImGui::Button("...", ImVec2(button, button)))
					ImGui::OpenPopup("ComponentMenu");
				ImGui::PopStyleColor();
				if (ImGui::BeginPopup("ComponentMenu"))
				{
					if (ImGui::MenuItem("Remove Component"))
						remove = true;
					ImGui::EndPopup();
				}
			}
			ImGui::PopID();
			return open;
		}

		std::string ChooseFile(const char* title, const std::filesystem::path& start,
							   const std::vector<std::string>& filters)
		{
			const std::vector<std::string> result = pfd::open_file(title, start.string(), filters).result();
			return result.empty() ? std::string() : result.front();
		}

	} // namespace

	// ------------------------------------------------------------------------------------------------
	// Hierarchy

	void EditorInterface::DrawHierarchy(EditorSession& session)
	{
		if (!ImGui::Begin("Hierarchy", &m_ShowHierarchy))
		{
			ImGui::End();
			return;
		}

		Scene& scene = session.GetScene();
		const bool playing = session.IsPlaying();
		const float addWidth = ImGui::GetFrameHeight() * 1.6f;
		ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x - addWidth - ImGui::GetStyle().ItemSpacing.x);
		ImGui::InputTextWithHint("##filter", "Search", &m_HierarchyFilter);
		ImGui::SameLine();
		ImGui::BeginDisabled(playing);
		if (ImGui::Button("+", ImVec2(addWidth, 0.0f)))
			ImGui::OpenPopup("CreateEntity");
		ImGui::EndDisabled();
		if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayShort))
			ImGui::SetTooltip("Create an entity");
		if (ImGui::BeginPopup("CreateEntity"))
		{
			if (ImGui::MenuItem("Empty Entity"))
				session.CreateEntity("Entity");
			if (ImGui::MenuItem("Cube"))
				session.CreateShape(PrimitiveShape::Cube);
			if (ImGui::MenuItem("Sphere"))
				session.CreateShape(PrimitiveShape::Sphere);
			if (ImGui::MenuItem("Plane"))
				session.CreateShape(PrimitiveShape::Plane);
			ImGui::Separator();
			if (ImGui::MenuItem("Sun"))
				session.CreateLight();
			if (ImGui::MenuItem("Point Light"))
				session.CreatePointLight();
			if (ImGui::MenuItem("Spot Light"))
				session.CreateSpotLight();
			if (ImGui::MenuItem("Camera"))
				session.CreateCamera();
			ImGui::Separator();
			if (ImGui::MenuItem("Prefab"))
				session.CreatePrefab("Prefab");
			ImGui::EndPopup();
		}

		ImGui::BeginChild("##entities", ImVec2(0.0f, 0.0f), ImGuiChildFlags_None);
		const std::string filter = Lower(m_HierarchyFilter);
		for (const Entity entity : scene.GetEntities())
		{
			if (scene.IsPrefab(entity) || scene.GetParent(entity).IsValid())
				continue;
			DrawHierarchyNode(session, entity, filter);
		}

		bool hasPrefabs = false;
		for (const Entity entity : scene.GetEntities())
			hasPrefabs = hasPrefabs || scene.IsPrefab(entity);
		if (hasPrefabs)
		{
			ImGui::Spacing();
			ImGui::SeparatorText("Prefabs");
			for (const Entity entity : scene.GetEntities())
			{
				if (!scene.IsPrefab(entity))
					continue;
				ImGui::PushID(static_cast<int>(entity.Index));
				Icon(IconShape::Cube, Theme::Accent, ImGui::GetFontSize());
				ImGui::SameLine();
				const std::string name = scene.GetPrefabName(entity);
				if (ImGui::Selectable(name.c_str(), session.GetSelection() == entity))
					session.Select(entity);
				if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayNormal))
					ImGui::SetTooltip("Prefabs are templates. Scripts spawn them with Tension.SpawnPrefab(\"%s\").",
									  name.c_str());
				ImGui::PopID();
			}
		}

		// Dropping onto empty space un-parents the entity.
		ImGui::Dummy(ImVec2(ImGui::GetContentRegionAvail().x,
							std::max(ImGui::GetContentRegionAvail().y, ImGui::GetFrameHeight())));
		if (!playing && ImGui::BeginDragDropTarget())
		{
			if (const ImGuiPayload* payload = ImGui::AcceptDragDropPayload(EntityPayload))
			{
				const Entity dragged = *static_cast<const Entity*>(payload->Data);
				if (!session.SetParent(dragged, Entity{}))
					ReportFailure(session);
			}
			ImGui::EndDragDropTarget();
		}
		if (ImGui::IsItemClicked(ImGuiMouseButton_Left))
			session.GetViewport().ClearSelection();
		if (!playing && ImGui::BeginPopupContextItem("##emptyContext"))
		{
			if (ImGui::MenuItem("Create Empty"))
				session.CreateEntity("Entity");
			if (ImGui::MenuItem("Create Cube"))
				session.CreateShape(PrimitiveShape::Cube);
			if (ImGui::MenuItem("Create Point Light"))
				session.CreatePointLight();
			ImGui::EndPopup();
		}
		ImGui::EndChild();

		if (m_PendingDestroy.IsValid())
		{
			if (session.Select(m_PendingDestroy) && !session.DestroySelection())
				ReportFailure(session);
			m_PendingDestroy = {};
		}
		ImGui::End();
	}

	void EditorInterface::DrawHierarchyNode(EditorSession& session, Entity entity, const std::string& filter)
	{
		Scene& scene = session.GetScene();
		const std::string tag = scene.GetTag(entity);
		const std::vector<Entity> children = scene.GetChildren(entity);

		// A filtered node shows when it or any descendant matches.
		if (!filter.empty())
		{
			bool matches = Lower(tag).find(filter) != std::string::npos;
			std::vector<Entity> pending = children;
			while (!matches && !pending.empty())
			{
				const Entity next = pending.back();
				pending.pop_back();
				matches = Lower(scene.GetTag(next)).find(filter) != std::string::npos;
				for (const Entity child : scene.GetChildren(next))
					pending.push_back(child);
			}
			if (!matches)
				return;
		}

		ImGui::PushID(static_cast<int>(entity.Index));
		ImGuiTreeNodeFlags flags = ImGuiTreeNodeFlags_OpenOnArrow | ImGuiTreeNodeFlags_OpenOnDoubleClick |
								   ImGuiTreeNodeFlags_SpanFullWidth | ImGuiTreeNodeFlags_FramePadding;
		if (children.empty())
			flags |= ImGuiTreeNodeFlags_Leaf;
		if (session.GetSelection() == entity)
			flags |= ImGuiTreeNodeFlags_Selected;
		if (!filter.empty())
			ImGui::SetNextItemOpen(true);

		ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(4.0f, 2.0f));
		const bool open = ImGui::TreeNodeEx("##node", flags, "%s", "");
		ImGui::PopStyleVar();
		const ImVec2 min = ImGui::GetItemRectMin();
		const ImVec2 max = ImGui::GetItemRectMax();

		if (ImGui::IsItemClicked(ImGuiMouseButton_Left) && !ImGui::IsItemToggledOpen())
			session.Select(entity);
		if (ImGui::IsItemHovered() && ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left))
		{
			session.Select(entity);
			session.FrameSelection();
		}
		if (m_ScrollTo == entity)
		{
			ImGui::SetScrollHereY();
			m_ScrollTo = {};
		}

		if (!session.IsPlaying())
		{
			if (ImGui::BeginDragDropSource())
			{
				ImGui::SetDragDropPayload(EntityPayload, &entity, sizeof(Entity));
				ImGui::Text("%s", tag.c_str());
				ImGui::EndDragDropSource();
			}
			if (ImGui::BeginDragDropTarget())
			{
				if (const ImGuiPayload* payload = ImGui::AcceptDragDropPayload(EntityPayload))
				{
					const Entity dragged = *static_cast<const Entity*>(payload->Data);
					if (dragged != entity && !session.SetParent(dragged, entity))
						ReportFailure(session);
				}
				ImGui::EndDragDropTarget();
			}
			DrawEntityContextMenu(session, entity);
		}

		// Icon and name, or the rename field.
		IconShape shape;
		ImU32 color;
		EntityIcon(scene, entity, shape, color);
		const float iconSize = ImGui::GetFontSize() * 0.95f;
		const float textX = min.x + ImGui::GetTreeNodeToLabelSpacing();
		DrawIcon(ImGui::GetWindowDrawList(), shape, ImVec2(textX + iconSize * 0.5f, (min.y + max.y) * 0.5f), iconSize,
				 color);
		if (m_RenameEntity == entity)
		{
			ImGui::SameLine(textX - ImGui::GetWindowPos().x + iconSize + 6.0f + ImGui::GetScrollX());
			ImGui::SetNextItemWidth(-FLT_MIN);
			ImGui::SetKeyboardFocusHere();
			if (ImGui::InputText("##rename", &m_RenameText,
								 ImGuiInputTextFlags_EnterReturnsTrue | ImGuiInputTextFlags_AutoSelectAll))
			{
				if (session.Select(entity) && !m_RenameText.empty() && !session.SetTag(m_RenameText))
					ReportFailure(session);
				m_RenameEntity = {};
			}
			if (ImGui::IsItemDeactivated() || ImGui::IsKeyPressed(ImGuiKey_Escape))
				m_RenameEntity = {};
		}
		else
		{
			ImGui::GetWindowDrawList()->AddText(
				ImVec2(textX + iconSize + 6.0f, min.y + (max.y - min.y - ImGui::GetFontSize()) * 0.5f),
				ImGui::GetColorU32(ImGuiCol_Text), tag.c_str());
		}

		if (open)
		{
			for (const Entity child : children)
				DrawHierarchyNode(session, child, filter);
			ImGui::TreePop();
		}
		ImGui::PopID();
	}

	void EditorInterface::DrawEntityContextMenu(EditorSession& session, Entity entity)
	{
		if (!ImGui::BeginPopupContextItem("##entityContext"))
			return;

		session.Select(entity);
		if (ImGui::MenuItem("Rename", "F2"))
		{
			m_RenameEntity = entity;
			m_RenameText = session.GetScene().GetTag(entity);
		}
		if (ImGui::MenuItem("Duplicate", "Ctrl+D") && !session.DuplicateSelection())
			ReportFailure(session);
		if (ImGui::MenuItem("Frame", "F"))
			session.FrameSelection();
		if (ImGui::MenuItem("Create Child"))
		{
			const Entity child = session.CreateEntity("Entity");
			if (child && !session.SetParent(child, entity))
				ReportFailure(session);
		}
		if (session.GetScene().GetParent(entity).IsValid() && ImGui::MenuItem("Unparent") &&
			!session.SetParent(entity, Entity{}))
			ReportFailure(session);
		ImGui::Separator();
		if (ImGui::MenuItem("Delete", "Del"))
			m_PendingDestroy = entity;
		ImGui::EndPopup();
	}

	// ------------------------------------------------------------------------------------------------
	// Inspector

	void EditorInterface::DrawInspector(EditorSession& session)
	{
		if (!ImGui::Begin("Inspector", &m_ShowInspector))
		{
			ImGui::End();
			return;
		}

		Scene& scene = session.GetScene();
		const Entity entity = session.GetSelection();
		if (!scene.IsAlive(entity))
		{
			ImGui::TextDisabled("Select an entity in the viewport or hierarchy.");
			ImGui::End();
			return;
		}

		const bool playing = session.IsPlaying();
		if (playing)
		{
			ImGui::PushStyleColor(ImGuiCol_Text, Theme::Warning);
			ImGui::TextWrapped("Playing. Values update live; stop play to edit.");
			ImGui::PopStyleColor();
		}
		ImGui::BeginDisabled(playing);

		// Name and prefab badge.
		IconShape shape;
		ImU32 color;
		EntityIcon(scene, entity, shape, color);
		Icon(shape, color, ImGui::GetFontSize() * 1.2f);
		ImGui::SameLine();
		std::string tag = scene.GetTag(entity);
		ImGui::SetNextItemWidth(-FLT_MIN);
		if (ImGui::InputText("##tag", &tag, ImGuiInputTextFlags_EnterReturnsTrue) && !tag.empty() &&
			!session.SetTag(tag))
			ReportFailure(session);
		if (scene.IsPrefab(entity))
		{
			ImGui::TextColored(ImGui::ColorConvertU32ToFloat4(Theme::Accent), "Prefab");
			ImGui::SameLine();
			ImGui::TextDisabled("spawned with Tension.SpawnPrefab(\"%s\")", scene.GetPrefabName(entity).c_str());
		}
		ImGui::Spacing();

		DrawComponents(session, entity);
		ImGui::Spacing();
		DrawAddComponent(session, entity);
		ImGui::EndDisabled();
		ImGui::End();
	}

	void EditorInterface::DrawComponents(EditorSession& session, Entity entity)
	{
		Scene& scene = session.GetScene();
		bool remove = false;
		const std::filesystem::path root = ProjectRoot(session);

		// Transform.
		if (ComponentHeader("Transform", IconShape::Empty, Theme::TextMuted, false, remove))
		{
			const TransformComponent transform = *scene.TryGetComponent<TransformComponent>(entity);
			// Euler angles are shown from a cached value so a drag across 90 degrees does not flip.
			if (m_EulerEntity != entity ||
				glm::abs(glm::dot(Quaternion(glm::radians(m_EulerDegrees)), transform.Rotation)) < 0.99999f)
			{
				m_EulerEntity = entity;
				m_EulerDegrees = glm::degrees(transform.GetEulerRadians());
			}

			Vector3 translation = transform.Translation;
			Vector3 scale = transform.Scale;
			bool changed = false;
			if (BeginProperties("##transform"))
			{
				changed = Vector3Control("Position", translation, 0.05f) || changed;
				changed = Vector3Control("Rotation", m_EulerDegrees, 0.5f, 0.0f, "%.1f") || changed;
				changed = Vector3Control("Scale", scale, 0.01f, 1.0f) || changed;
				EndProperties();
			}
			if (changed && !session.SetTransform(translation, glm::radians(m_EulerDegrees), scale))
				ReportFailure(session);
			ImGui::TreePop();
		}

		if (const PrimitiveComponent* existing = scene.TryGetComponent<PrimitiveComponent>(entity))
		{
			remove = false;
			if (ComponentHeader("Shape", IconShape::Cube, Theme::MeshFile, true, remove))
			{
				PrimitiveComponent primitive = *existing;
				int shape = static_cast<int>(primitive.Shape);
				const char* shapes[] = {"Cube", "Sphere", "Plane"};
				bool changed = false;
				if (BeginProperties("##primitive"))
				{
					changed = ComboControl("Shape", shape, shapes, 3) || changed;
					changed = Vector3Control("Size", primitive.Size, 0.01f, 1.0f) || changed;
					EndProperties();
				}
				primitive.Shape = static_cast<PrimitiveShape>(shape);
				if (changed && !session.SetPrimitive(primitive))
					ReportFailure(session);
				ImGui::TreePop();
			}
			if (remove && !session.RemoveComponentByName(PrimitiveComponent::TypeName))
				ReportFailure(session);
		}

		if (const MeshComponent* existing = scene.TryGetComponent<MeshComponent>(entity))
		{
			remove = false;
			if (ComponentHeader("Mesh", IconShape::Cube, Theme::MeshFile, true, remove))
			{
				if (BeginProperties("##mesh"))
				{
					bool browse = false;
					const std::optional<std::string> dropped =
						AssetControl("Model", existing->AssetPath, AssetKind::Mesh, browse);
					EndProperties();
					std::string chosen = dropped.value_or(std::string());
					if (browse)
						chosen = ChooseFile("Choose a glTF model", root, {"glTF", "*.gltf *.glb"});
					if ((dropped.has_value() || !chosen.empty()) && !session.SetMesh(chosen))
						ReportFailure(session);
				}
				ImGui::TreePop();
			}
			if (remove && !session.RemoveComponentByName(MeshComponent::TypeName))
				ReportFailure(session);
		}

		if (const MaterialComponent* existing = scene.TryGetComponent<MaterialComponent>(entity))
		{
			remove = false;
			if (ComponentHeader("Material", IconShape::Sun, Theme::ImageFile, true, remove))
			{
				MaterialComponent material = *existing;
				bool changed = false;
				if (BeginProperties("##material"))
				{
					changed = ColorControl("Base Color", material.BaseColorFactor) || changed;
					changed = SliderControl("Metallic", material.MetallicFactor, 0.0f, 1.0f) || changed;
					changed = SliderControl("Roughness", material.RoughnessFactor, 0.0f, 1.0f) || changed;
					changed = ColorControl("Emissive", material.EmissiveFactor, true) || changed;
					bool browse = false;
					if (const std::optional<std::string> texture =
							AssetControl("Texture", material.BaseColorTexture, AssetKind::Image, browse))
					{
						material.BaseColorTexture = *texture;
						changed = true;
					}
					if (browse)
					{
						const std::string chosen =
							ChooseFile("Choose a texture", root, {"Images", "*.png *.jpg *.jpeg"});
						if (!chosen.empty())
						{
							material.BaseColorTexture = chosen;
							changed = true;
						}
					}
					changed = FloatControl("UV Scale", material.UvScale, 0.01f, 0.01f, 1000.0f, "%.2f",
										   "Repeats the texture this many times across each face") ||
							  changed;
					changed = CheckboxControl("Unlit", material.Unlit, "Ignore lighting: draw the base color as-is") ||
							  changed;
					EndProperties();
				}
				if (changed && !session.SetMaterial(material))
					ReportFailure(session);
				ImGui::TreePop();
			}
			if (remove && !session.RemoveMaterial())
				ReportFailure(session);
		}

		if (const RigidBodyComponent* existing = scene.TryGetComponent<RigidBodyComponent>(entity))
		{
			remove = false;
			if (ComponentHeader("Rigid Body", IconShape::Cube, Theme::Accent, true, remove))
			{
				RigidBodyComponent body = *existing;
				int type = static_cast<int>(body.Type);
				const char* types[] = {"Static", "Kinematic", "Dynamic"};
				if (BeginProperties("##rigidbody"))
				{
					if (ComboControl("Type", type, types, 3) && !session.AddRigidBody(static_cast<BodyType>(type)))
						ReportFailure(session);
					if (FloatControl("Mass", body.Mass, 0.05f, 0.001f, 100000.0f, "%.2f kg") &&
						!session.SetMass(body.Mass))
						ReportFailure(session);
					bool damping = FloatControl("Linear Damping", body.LinearDamping, 0.01f, 0.0f, 100.0f);
					damping = FloatControl("Angular Damping", body.AngularDamping, 0.01f, 0.0f, 100.0f) || damping;
					if (damping && !session.SetDamping(body.LinearDamping, body.AngularDamping))
						ReportFailure(session);
					if (CheckboxControl("Gravity", body.GravityEnabled) &&
						!session.SetGravityEnabled(body.GravityEnabled))
						ReportFailure(session);
					if (CheckboxControl("Lock Rotation", body.RotationLocked,
										"Keeps the body upright, for characters") &&
						!session.SetRotationLocked(body.RotationLocked))
						ReportFailure(session);
					if (Vector3Control("Start Velocity", body.LinearVelocity) &&
						!session.SetLinearVelocity(body.LinearVelocity))
						ReportFailure(session);
					EndProperties();
				}
				if (!scene.HasComponent<BoxColliderComponent>(entity) &&
					!scene.HasComponent<SphereColliderComponent>(entity) &&
					!scene.HasComponent<CapsuleColliderComponent>(entity))
				{
					ImGui::PushStyleColor(ImGuiCol_Text, Theme::Warning);
					ImGui::TextWrapped("Add a collider so this body can touch other bodies.");
					ImGui::PopStyleColor();
				}
				ImGui::TreePop();
			}
			if (remove && !session.RemoveRigidBody())
				ReportFailure(session);
		}

		const auto colliderMaterial = [&](ColliderMaterial& material)
		{
			bool changed = SliderControl("Friction", material.Friction, 0.0f, 2.0f);
			changed = SliderControl("Bounciness", material.Restitution, 0.0f, 1.0f) || changed;
			changed = CheckboxControl("Trigger", material.IsTrigger,
									  "Detects overlaps without blocking. Check with Tension.IsTriggerOverlapping") ||
					  changed;
			return changed;
		};

		if (const BoxColliderComponent* existing = scene.TryGetComponent<BoxColliderComponent>(entity))
		{
			remove = false;
			if (ComponentHeader("Box Collider", IconShape::Cube, IM_COL32(120, 220, 120, 255), true, remove))
			{
				BoxColliderComponent collider = *existing;
				bool changed = false;
				if (BeginProperties("##box"))
				{
					changed = Vector3Control("Half Size", collider.HalfExtents, 0.01f, 0.5f) || changed;
					changed = Vector3Control("Offset", collider.Offset, 0.01f) || changed;
					changed = colliderMaterial(collider) || changed;
					EndProperties();
				}
				if (changed && !session.SetBoxCollider(collider))
					ReportFailure(session);
				ImGui::TreePop();
			}
			if (remove && !session.RemoveComponentByName(BoxColliderComponent::TypeName))
				ReportFailure(session);
		}

		if (const SphereColliderComponent* existing = scene.TryGetComponent<SphereColliderComponent>(entity))
		{
			remove = false;
			if (ComponentHeader("Sphere Collider", IconShape::Empty, IM_COL32(120, 220, 120, 255), true, remove))
			{
				SphereColliderComponent collider = *existing;
				bool changed = false;
				if (BeginProperties("##sphere"))
				{
					changed = FloatControl("Radius", collider.Radius, 0.01f, 0.001f, 10000.0f) || changed;
					changed = Vector3Control("Offset", collider.Offset, 0.01f) || changed;
					changed = colliderMaterial(collider) || changed;
					EndProperties();
				}
				if (changed && !session.SetSphereCollider(collider))
					ReportFailure(session);
				ImGui::TreePop();
			}
			if (remove && !session.RemoveComponentByName(SphereColliderComponent::TypeName))
				ReportFailure(session);
		}

		if (const CapsuleColliderComponent* existing = scene.TryGetComponent<CapsuleColliderComponent>(entity))
		{
			remove = false;
			if (ComponentHeader("Capsule Collider", IconShape::Empty, IM_COL32(120, 220, 120, 255), true, remove))
			{
				CapsuleColliderComponent collider = *existing;
				bool changed = false;
				if (BeginProperties("##capsule"))
				{
					changed = FloatControl("Radius", collider.Radius, 0.01f, 0.001f, 10000.0f) || changed;
					changed = FloatControl("Height", collider.Height, 0.01f, 0.0f, 10000.0f, "%.3f",
										   "Distance between the centers of the end spheres") ||
							  changed;
					changed = Vector3Control("Offset", collider.Offset, 0.01f) || changed;
					changed = colliderMaterial(collider) || changed;
					EndProperties();
				}
				if (changed && !session.SetCapsuleCollider(collider))
					ReportFailure(session);
				ImGui::TreePop();
			}
			if (remove && !session.RemoveComponentByName(CapsuleColliderComponent::TypeName))
				ReportFailure(session);
		}

		if (const ScriptComponent* existing = scene.TryGetComponent<ScriptComponent>(entity))
		{
			remove = false;
			if (ComponentHeader("Script", IconShape::Script, Theme::ScriptFile, true, remove))
			{
				const std::string name = existing->Name.empty() ? std::string("(embedded script)") : existing->Name;
				const std::filesystem::path resolved = session.ResolveAsset(existing->Name);
				if (BeginProperties("##script"))
				{
					bool browse = false;
					const std::optional<std::string> dropped =
						AssetControl("File", existing->Name, AssetKind::Script, browse);
					std::string chosen = dropped.value_or(std::string());
					if (browse)
						chosen = ChooseFile("Choose a Lua script", root / "scripts", {"Lua", "*.lua"});
					if (!chosen.empty() && !session.SetScriptFile(chosen))
						ReportFailure(session);
					PropertyLabel("Source");
					const auto lines = std::count(existing->Source.begin(), existing->Source.end(), '\n') + 1;
					ImGui::TextDisabled("%lld lines", static_cast<long long>(lines));
					EndProperties();
				}
				const float width = (ImGui::GetContentRegionAvail().x - ImGui::GetStyle().ItemSpacing.x) * 0.5f;
				ImGui::BeginDisabled(resolved.empty());
				if (ImGui::Button("Edit Script", ImVec2(width, 0.0f)))
					OpenScript(resolved);
				ImGui::SameLine();
				if (ImGui::Button("Reload From File", ImVec2(width, 0.0f)))
					Status(std::to_string(session.ReloadScriptFiles()) + " scripts reloaded");
				ImGui::EndDisabled();
				if (resolved.empty())
					ImGui::TextDisabled("%s is stored in the scene. Choose a .lua file to edit it.", name.c_str());
				ImGui::TreePop();
			}
			if (remove && !session.RemoveScript())
				ReportFailure(session);
		}

		if (const CameraComponent* existing = scene.TryGetComponent<CameraComponent>(entity))
		{
			remove = false;
			if (ComponentHeader("Camera", IconShape::Camera, Theme::CameraIcon, true, remove))
			{
				CameraComponent camera = *existing;
				float degrees = glm::degrees(camera.FieldOfView);
				bool changed = false;
				if (BeginProperties("##camera"))
				{
					changed =
						SliderControl("Field of View", degrees, 10.0f, 150.0f, "%.0f deg", "Vertical angle") || changed;
					changed = FloatControl("Near", camera.NearPlane, 0.01f, 0.001f, 100.0f) || changed;
					changed = FloatControl("Far", camera.FarPlane, 1.0f, 1.0f, 100000.0f) || changed;
					changed = CheckboxControl("Primary", camera.Primary, "Play uses the primary camera") || changed;
					EndProperties();
				}
				camera.FieldOfView = glm::radians(degrees);
				if (changed && !session.SetCamera(camera))
					ReportFailure(session);
				ImGui::TreePop();
			}
			if (remove && !session.RemoveComponentByName(CameraComponent::TypeName))
				ReportFailure(session);
		}

		if (const DirectionalLightComponent* existing = scene.TryGetComponent<DirectionalLightComponent>(entity))
		{
			remove = false;
			if (ComponentHeader("Sun Light", IconShape::Sun, Theme::Light, true, remove))
			{
				DirectionalLightComponent light = *existing;
				bool changed = false;
				if (BeginProperties("##sun"))
				{
					changed = ColorControl("Color", light.Color) || changed;
					changed = FloatControl("Intensity", light.Intensity, 0.05f, 0.0f, 100.0f) || changed;
					changed = CheckboxControl("Shadows", light.CastShadows) || changed;
					EndProperties();
				}
				ImGui::TextDisabled("Rotate this entity to move the sun. The sky follows it.");
				if (changed && !session.SetLight(light))
					ReportFailure(session);
				ImGui::TreePop();
			}
			if (remove && !session.RemoveComponentByName(DirectionalLightComponent::TypeName))
				ReportFailure(session);
		}

		if (const PointLightComponent* existing = scene.TryGetComponent<PointLightComponent>(entity))
		{
			remove = false;
			if (ComponentHeader("Point Light", IconShape::Bulb, Theme::Light, true, remove))
			{
				PointLightComponent light = *existing;
				bool changed = false;
				if (BeginProperties("##point"))
				{
					changed = ColorControl("Color", light.Color) || changed;
					changed = FloatControl("Intensity", light.Intensity, 0.1f, 0.0f, 100000.0f) || changed;
					changed = FloatControl("Range", light.Range, 0.05f, 0.01f, 10000.0f, "%.2f m") || changed;
					EndProperties();
				}
				if (changed && !session.SetPointLight(light))
					ReportFailure(session);
				ImGui::TreePop();
			}
			if (remove && !session.RemoveComponentByName(PointLightComponent::TypeName))
				ReportFailure(session);
		}

		if (const SpotLightComponent* existing = scene.TryGetComponent<SpotLightComponent>(entity))
		{
			remove = false;
			if (ComponentHeader("Spot Light", IconShape::Spot, Theme::Light, true, remove))
			{
				SpotLightComponent light = *existing;
				float inner = glm::degrees(light.InnerAngle);
				float outer = glm::degrees(light.OuterAngle);
				bool changed = false;
				if (BeginProperties("##spot"))
				{
					changed = ColorControl("Color", light.Color) || changed;
					changed = FloatControl("Intensity", light.Intensity, 0.1f, 0.0f, 100000.0f) || changed;
					changed = FloatControl("Range", light.Range, 0.05f, 0.01f, 10000.0f, "%.2f m") || changed;
					changed = SliderControl("Inner Angle", inner, 0.0f, 89.0f, "%.0f deg") || changed;
					changed = SliderControl("Outer Angle", outer, 1.0f, 89.0f, "%.0f deg") || changed;
					EndProperties();
				}
				light.InnerAngle = glm::radians(std::min(inner, outer));
				light.OuterAngle = glm::radians(outer);
				if (changed && !session.SetSpotLight(light))
					ReportFailure(session);
				ImGui::TreePop();
			}
			if (remove && !session.RemoveComponentByName(SpotLightComponent::TypeName))
				ReportFailure(session);
		}

		if (const SoundComponent* existing = scene.TryGetComponent<SoundComponent>(entity))
		{
			remove = false;
			if (ComponentHeader("Sound", IconShape::Sound, Theme::SoundFile, true, remove))
			{
				SoundComponent sound = *existing;
				bool changed = false;
				if (BeginProperties("##sound"))
				{
					bool browse = false;
					if (const std::optional<std::string> dropped =
							AssetControl("Clip", sound.AssetPath, AssetKind::Sound, browse))
					{
						sound.AssetPath = *dropped;
						changed = true;
					}
					if (browse)
					{
						const std::string chosen =
							ChooseFile("Choose a sound", root, {"Audio", "*.wav *.mp3 *.ogg *.flac"});
						if (!chosen.empty())
						{
							sound.AssetPath = chosen;
							changed = true;
						}
					}
					changed = SliderControl("Volume", sound.Volume, 0.0f, 1.0f) || changed;
					changed = CheckboxControl("Loop", sound.Loop) || changed;
					changed = CheckboxControl("Play on Start", sound.PlayOnStart) || changed;
					EndProperties();
				}
				if (changed && !session.SetSound(sound))
					ReportFailure(session);
				ImGui::TreePop();
			}
			if (remove && !session.RemoveSound())
				ReportFailure(session);
		}
	}

	void EditorInterface::DrawAddComponent(EditorSession& session, Entity entity)
	{
		Scene& scene = session.GetScene();
		const float width = ImGui::GetContentRegionAvail().x;
		if (ColoredButton("Add Component", Theme::AccentDim, ImVec2(width, ImGui::GetFrameHeight() * 1.2f)))
			ImGui::OpenPopup("AddComponent");
		if (!ImGui::BeginPopup("AddComponent"))
			return;

		const bool hasShape =
			scene.HasComponent<PrimitiveComponent>(entity) || scene.HasComponent<MeshComponent>(entity);
		const std::filesystem::path root = ProjectRoot(session);

		ImGui::SeparatorText("Rendering");
		if (ImGui::MenuItem("Shape", nullptr, false, !hasShape))
			session.SetPrimitive(PrimitiveComponent{});
		if (ImGui::MenuItem("Mesh (glTF)...", nullptr, false, !hasShape))
		{
			const std::string chosen = ChooseFile("Choose a glTF model", root, {"glTF", "*.gltf *.glb"});
			if (!chosen.empty() && !session.SetMesh(chosen))
				ReportFailure(session);
		}
		if (ImGui::MenuItem("Material", nullptr, false, !scene.HasComponent<MaterialComponent>(entity)))
			session.SetMaterial(MaterialComponent{});

		ImGui::SeparatorText("Physics");
		if (ImGui::MenuItem("Rigid Body", nullptr, false, !scene.HasComponent<RigidBodyComponent>(entity)))
			session.AddRigidBody(BodyType::Dynamic);
		if (ImGui::MenuItem("Box Collider", nullptr, false, !scene.HasComponent<BoxColliderComponent>(entity)))
			session.SetBoxCollider(BoxColliderComponent{});
		if (ImGui::MenuItem("Sphere Collider", nullptr, false, !scene.HasComponent<SphereColliderComponent>(entity)))
			session.SetSphereCollider(SphereColliderComponent{});
		if (ImGui::MenuItem("Capsule Collider", nullptr, false, !scene.HasComponent<CapsuleColliderComponent>(entity)))
			session.SetCapsuleCollider(CapsuleColliderComponent{});

		ImGui::SeparatorText("Behavior");
		const bool hasScript = scene.HasComponent<ScriptComponent>(entity);
		if (ImGui::MenuItem("New Script", nullptr, false, !hasScript))
		{
			std::error_code error;
			std::filesystem::create_directories(root / "scripts", error);
			std::string stem;
			for (const char character : scene.GetTag(entity))
			{
				if (std::isalnum(static_cast<unsigned char>(character)) != 0)
					stem += character;
			}
			const std::filesystem::path path = UniquePath(root / "scripts", stem.empty() ? "Script" : stem, ".lua");
			if (WriteText(path, kScriptTemplate) && session.SetScriptFile(path))
				OpenScript(path);
			else
				ReportFailure(session);
		}
		if (ImGui::MenuItem("Existing Script...", nullptr, false, !hasScript))
		{
			const std::string chosen = ChooseFile("Choose a Lua script", root, {"Lua", "*.lua"});
			if (!chosen.empty() && !session.SetScriptFile(chosen))
				ReportFailure(session);
		}

		ImGui::SeparatorText("Lights and Camera");
		if (ImGui::MenuItem("Camera", nullptr, false, !scene.HasComponent<CameraComponent>(entity)))
			session.SetCamera(CameraComponent{});
		if (ImGui::MenuItem("Sun Light", nullptr, false, !scene.HasComponent<DirectionalLightComponent>(entity)))
			session.SetLight(DirectionalLightComponent{});
		if (ImGui::MenuItem("Point Light", nullptr, false, !scene.HasComponent<PointLightComponent>(entity)))
			session.SetPointLight(PointLightComponent{});
		if (ImGui::MenuItem("Spot Light", nullptr, false, !scene.HasComponent<SpotLightComponent>(entity)))
			session.SetSpotLight(SpotLightComponent{});

		ImGui::SeparatorText("Audio");
		if (ImGui::MenuItem("Sound...", nullptr, false, !scene.HasComponent<SoundComponent>(entity)))
		{
			const std::string chosen = ChooseFile("Choose a sound", root, {"Audio", "*.wav *.mp3 *.ogg *.flac"});
			if (!chosen.empty())
			{
				SoundComponent sound;
				sound.AssetPath = chosen;
				if (!session.SetSound(sound))
					ReportFailure(session);
			}
		}
		ImGui::EndPopup();
	}

	// ------------------------------------------------------------------------------------------------
	// Scene settings

	void EditorInterface::DrawSceneSettings(EditorSession& session)
	{
		if (!ImGui::Begin("Scene Settings", &m_ShowSettings))
		{
			ImGui::End();
			return;
		}

		ImGui::BeginDisabled(session.IsPlaying());
		SceneSettings settings = session.GetScene().GetSettings();
		bool changed = false;

		ImGui::SeparatorText("Environment");
		if (BeginProperties("##environment"))
		{
			bool browse = false;
			if (const std::optional<std::string> hdri =
					AssetControl("Sky (HDRI)", settings.Environment, AssetKind::Environment, browse))
			{
				if (!session.SetEnvironment(*hdri))
					ReportFailure(session);
				settings = session.GetScene().GetSettings();
			}
			if (browse)
			{
				const std::string chosen =
					ChooseFile("Choose an HDRI (polyhaven.com/hdris)", ProjectRoot(session), {"Radiance HDR", "*.hdr"});
				if (!chosen.empty() && !session.SetEnvironment(chosen))
					ReportFailure(session);
				settings = session.GetScene().GetSettings();
			}
			changed = FloatControl("Intensity", settings.EnvironmentIntensity, 0.01f, 0.0f, 100.0f) || changed;
			float rotation = glm::degrees(settings.EnvironmentRotation);
			if (SliderControl("Rotation", rotation, -180.0f, 180.0f, "%.0f deg"))
			{
				settings.EnvironmentRotation = glm::radians(rotation);
				changed = true;
			}
			changed = CheckboxControl("Show Sky", settings.ShowSky) || changed;
			if (!settings.ShowSky)
				changed = ColorControl("Background", settings.BackgroundColor) || changed;
			EndProperties();
		}
		if (settings.Environment.empty())
			ImGui::TextDisabled("No HDRI: the procedural sky follows the sun light.");

		ImGui::SeparatorText("Shadows");
		if (BeginProperties("##shadows"))
		{
			changed = CheckboxControl("Enabled", settings.Shadows) || changed;
			changed = FloatControl("Distance", settings.ShadowDistance, 0.5f, 1.0f, 2000.0f, "%.0f m",
								   "Shadows fade out beyond this distance from the camera") ||
					  changed;
			changed = SliderControl("Softness", settings.ShadowSoftness, 0.0f, 8.0f) || changed;
			EndProperties();
		}

		ImGui::SeparatorText("Post Processing");
		if (BeginProperties("##post"))
		{
			changed = FloatControl("Exposure", settings.Exposure, 0.01f, 0.0f, 64.0f) || changed;
			int tonemap = static_cast<int>(settings.Tonemap);
			const char* tonemaps[] = {"ACES", "AgX", "None"};
			if (ComboControl("Tonemapper", tonemap, tonemaps, 3))
			{
				settings.Tonemap = static_cast<ToneMapping>(tonemap);
				changed = true;
			}
			changed = CheckboxControl("Bloom", settings.Bloom) || changed;
			if (settings.Bloom)
				changed = SliderControl("Bloom Strength", settings.BloomStrength, 0.0f, 0.3f, "%.3f") || changed;
			changed = CheckboxControl("Ambient Occlusion", settings.AmbientOcclusion) || changed;
			if (settings.AmbientOcclusion)
			{
				changed = SliderControl("AO Radius", settings.AmbientOcclusionRadius, 0.05f, 3.0f) || changed;
				changed = SliderControl("AO Intensity", settings.AmbientOcclusionIntensity, 0.0f, 4.0f) || changed;
			}
			changed = CheckboxControl("Anti-aliasing", settings.AntiAliasing, "FXAA") || changed;
			changed = SliderControl("Vignette", settings.Vignette, 0.0f, 1.0f) || changed;
			EndProperties();
		}

		ImGui::SeparatorText("Physics");
		if (BeginProperties("##physics"))
		{
			Vector3 gravity = session.GetScene().GetGravity();
			if (Vector3Control("Gravity", gravity, 0.05f) && !session.SetGravity(gravity))
				ReportFailure(session);
			EndProperties();
		}

		if (changed && !session.SetSettings(settings))
			ReportFailure(session);
		ImGui::EndDisabled();
		ImGui::End();
	}

	// ------------------------------------------------------------------------------------------------
	// Content browser

	void EditorInterface::RefreshContent(const std::filesystem::path& directory)
	{
		m_ContentEntries.clear();
		std::error_code error;
		for (const auto& item : std::filesystem::directory_iterator(directory, error))
		{
			const std::string name = item.path().filename().string();
			if (name.empty() || name.front() == '.')
				continue;
			ContentEntry entry;
			entry.Path = item.path();
			entry.Name = name;
			entry.Kind = ClassifyAsset(item.path());
			m_ContentEntries.push_back(std::move(entry));
		}
		std::sort(m_ContentEntries.begin(), m_ContentEntries.end(),
				  [](const ContentEntry& a, const ContentEntry& b)
				  {
					  if ((a.Kind == AssetKind::Directory) != (b.Kind == AssetKind::Directory))
						  return a.Kind == AssetKind::Directory;
					  return Lower(a.Name) < Lower(b.Name);
				  });
	}

	void EditorInterface::DrawContentBrowser(EditorSession& session)
	{
		if (!ImGui::Begin("Content", &m_ShowContent))
		{
			ImGui::End();
			return;
		}

		const std::filesystem::path root = ProjectRoot(session);
		std::error_code error;
		if (m_ContentDirectory.empty() || !std::filesystem::is_directory(m_ContentDirectory, error) ||
			m_ContentDirectory.lexically_relative(root).string().starts_with(".."))
			m_ContentDirectory = root;
		if (ImGui::GetTime() - m_ContentRefreshTime > 1.5)
		{
			RefreshContent(m_ContentDirectory);
			m_ContentRefreshTime = ImGui::GetTime();
		}

		// Toolbar: up, breadcrumb, filter, import.
		const float toolbarRight = ImGui::GetCursorPosX() + ImGui::GetContentRegionAvail().x;
		ImGui::BeginDisabled(m_ContentDirectory == root);
		if (ImGui::ArrowButton("##up", ImGuiDir_Up))
		{
			m_ContentDirectory = m_ContentDirectory.parent_path();
			m_ContentRefreshTime = 0.0;
		}
		ImGui::EndDisabled();
		ImGui::SameLine();
		std::vector<std::filesystem::path> crumbs;
		for (std::filesystem::path current = m_ContentDirectory;; current = current.parent_path())
		{
			crumbs.push_back(current);
			if (current == root || current == current.parent_path())
				break;
		}
		std::reverse(crumbs.begin(), crumbs.end());
		for (std::size_t index = 0; index < crumbs.size(); ++index)
		{
			if (index > 0)
			{
				ImGui::SameLine(0.0f, 2.0f);
				ImGui::TextDisabled("/");
				ImGui::SameLine(0.0f, 2.0f);
			}
			ImGui::PushID(static_cast<int>(index));
			const std::string label = index == 0 ? std::string("Project") : crumbs[index].filename().string();
			if (ImGui::SmallButton(label.c_str()))
			{
				m_ContentDirectory = crumbs[index];
				m_ContentRefreshTime = 0.0;
			}
			ImGui::PopID();
		}
		const float importWidth = ImGui::CalcTextSize("Import...").x + ImGui::GetStyle().FramePadding.x * 2.0f;
		const float filterWidth = ImGui::GetFontSize() * 10.0f;
		ImGui::SameLine(toolbarRight - importWidth - filterWidth - ImGui::GetStyle().ItemSpacing.x);
		ImGui::SetNextItemWidth(filterWidth);
		ImGui::InputTextWithHint("##contentFilter", "Filter", &m_ContentFilter);
		ImGui::SameLine();
		ImGui::BeginDisabled(session.IsPlaying());
		if (ImGui::Button("Import..."))
			ImportAssets(session);
		ImGui::EndDisabled();
		ImGui::Separator();

		ImGui::BeginChild("##tiles");
		const float padding = ImGui::GetStyle().ItemSpacing.x;
		const float tile = m_ContentTileSize;
		const int columns =
			std::max(1, static_cast<int>((ImGui::GetContentRegionAvail().x + padding) / (tile + padding)));
		const std::string filter = Lower(m_ContentFilter);
		int column = 0;
		const ContentEntry* opened = nullptr;
		for (const ContentEntry& entry : m_ContentEntries)
		{
			if (!filter.empty() && Lower(entry.Name).find(filter) == std::string::npos)
				continue;

			ImGui::PushID(entry.Name.c_str());
			ImGui::BeginGroup();
			const ImVec2 start = ImGui::GetCursorScreenPos();
			ImGui::InvisibleButton("##tile", ImVec2(tile, tile));
			const bool hovered = ImGui::IsItemHovered();
			if (hovered && ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left))
				opened = &entry;
			if (ImGui::BeginDragDropSource())
			{
				const std::string payload = PathToUtf8(entry.Path);
				ImGui::SetDragDropPayload(AssetPayload, payload.data(), payload.size());
				ImGui::Text("%s", entry.Name.c_str());
				ImGui::EndDragDropSource();
			}
			if (ImGui::BeginPopupContextItem("##assetContext"))
			{
				if (ImGui::MenuItem("Open"))
					opened = &entry;
				if (ImGui::MenuItem("Show in File Browser"))
					OpenExternally(entry.Kind == AssetKind::Directory ? entry.Path : entry.Path.parent_path());
				if (ImGui::MenuItem("Copy Path"))
					ImGui::SetClipboardText(PathToUtf8(entry.Path.lexically_relative(root)).c_str());
				ImGui::EndPopup();
			}

			ImDrawList* drawList = ImGui::GetWindowDrawList();
			if (hovered)
				drawList->AddRectFilled(start, ImVec2(start.x + tile, start.y + tile), IM_COL32(255, 255, 255, 18),
										6.0f);
			const ImU32 color = AssetColor(entry.Kind);
			const ImVec2 iconCenter(start.x + tile * 0.5f, start.y + tile * 0.42f);
			IconShape shape = IconShape::File;
			if (entry.Kind == AssetKind::Directory)
				shape = IconShape::Folder;
			else if (entry.Kind == AssetKind::Mesh)
				shape = IconShape::Cube;
			else if (entry.Kind == AssetKind::Script)
				shape = IconShape::Script;
			else if (entry.Kind == AssetKind::Sound)
				shape = IconShape::Sound;
			DrawIcon(drawList, shape, iconCenter, tile * 0.5f, color);
			if (entry.Kind != AssetKind::Directory && shape == IconShape::File)
			{
				const char* label = AssetLabel(entry.Kind);
				const ImVec2 labelSize = ImGui::CalcTextSize(label);
				const float scale = 0.75f;
				drawList->AddText(
					ImGui::GetFont(), ImGui::GetFontSize() * scale,
					ImVec2(iconCenter.x - labelSize.x * scale * 0.5f, iconCenter.y - labelSize.y * scale * 0.5f), color,
					label);
			}

			// Name under the icon, shortened to fit.
			std::string name = entry.Name;
			while (name.size() > 4 && ImGui::CalcTextSize(name.c_str()).x > tile)
				name = name.substr(0, name.size() - 4) + "...";
			const float nameWidth = ImGui::CalcTextSize(name.c_str()).x;
			drawList->AddText(ImVec2(start.x + (tile - nameWidth) * 0.5f, start.y + tile * 0.8f),
							  ImGui::GetColorU32(ImGuiCol_Text), name.c_str());
			if (hovered && name != entry.Name)
				ImGui::SetTooltip("%s", entry.Name.c_str());
			ImGui::EndGroup();
			ImGui::PopID();

			if (++column < columns)
				ImGui::SameLine();
			else
				column = 0;
		}
		if (m_ContentEntries.empty())
			ImGui::TextDisabled(
				"This folder is empty. Drag files here with Import, or right-click to create a script.");

		if (ImGui::BeginPopupContextWindow("##contentContext",
										   ImGuiPopupFlags_MouseButtonRight | ImGuiPopupFlags_NoOpenOverItems))
		{
			if (ImGui::MenuItem("New Script"))
			{
				const std::filesystem::path path = UniquePath(m_ContentDirectory, "NewScript", ".lua");
				if (WriteText(path, kScriptTemplate))
					OpenScript(path);
				m_ContentRefreshTime = 0.0;
			}
			if (ImGui::MenuItem("New Folder"))
			{
				std::filesystem::create_directory(UniquePath(m_ContentDirectory, "New Folder", ""), error);
				m_ContentRefreshTime = 0.0;
			}
			if (ImGui::MenuItem("Refresh"))
				m_ContentRefreshTime = 0.0;
			if (ImGui::MenuItem("Show in File Browser"))
				OpenExternally(m_ContentDirectory);
			ImGui::EndPopup();
		}
		ImGui::EndChild();

		if (opened != nullptr)
		{
			const ContentEntry entry = *opened;
			OpenAsset(session, entry);
		}
		ImGui::End();
	}

	// ------------------------------------------------------------------------------------------------
	// Console

	void EditorInterface::DrawConsole(EditorServices& services)
	{
		if (!ImGui::Begin("Console", &m_ShowConsole) || services.Console == nullptr)
		{
			ImGui::End();
			return;
		}

		EditorConsole& console = *services.Console;
		if (ImGui::Button("Clear"))
			console.Clear();
		ImGui::SameLine();
		const auto toggle = [](const char* label, std::size_t count, bool& value, ImU32 color)
		{
			char text[64];
			std::snprintf(text, sizeof(text), "%s %zu", label, count);
			if (value)
				ImGui::PushStyleColor(ImGuiCol_Button, ImGui::GetStyleColorVec4(ImGuiCol_HeaderActive));
			ImGui::PushStyleColor(ImGuiCol_Text, color);
			if (ImGui::Button(text))
				value = !value;
			ImGui::PopStyleColor(value ? 2 : 1);
		};
		toggle("Info", console.Count(LogLevel::Info) + console.Count(LogLevel::Trace), m_ConsoleShowInfo,
			   ImGui::GetColorU32(ImGuiCol_Text));
		ImGui::SameLine();
		toggle("Warnings", console.Count(LogLevel::Warn), m_ConsoleShowWarnings, Theme::Warning);
		ImGui::SameLine();
		toggle("Errors", console.Count(LogLevel::Error), m_ConsoleShowErrors, Theme::Error);
		ImGui::SameLine();
		ImGui::Checkbox("Auto-scroll", &m_ConsoleAutoScroll);
		ImGui::SameLine();
		ImGui::SetNextItemWidth(-FLT_MIN);
		ImGui::InputTextWithHint("##consoleFilter", "Filter", &m_ConsoleFilter);
		ImGui::Separator();

		ImGui::BeginChild("##log", ImVec2(0.0f, 0.0f), ImGuiChildFlags_None, ImGuiWindowFlags_HorizontalScrollbar);
		ImFont* mono = services.ImGui != nullptr ? services.ImGui->GetFont(FontRole::Monospace) : nullptr;
		if (mono != nullptr)
			ImGui::PushFont(mono, 0.0f);

		const std::string filter = Lower(m_ConsoleFilter);
		std::vector<const ConsoleEntry*> visible;
		for (const ConsoleEntry& entry : console.Entries())
		{
			const bool levelShown =
				(entry.Level == LogLevel::Error && m_ConsoleShowErrors) ||
				(entry.Level == LogLevel::Warn && m_ConsoleShowWarnings) ||
				((entry.Level == LogLevel::Info || entry.Level == LogLevel::Trace) && m_ConsoleShowInfo);
			if (levelShown && (filter.empty() || Lower(entry.Text).find(filter) != std::string::npos))
				visible.push_back(&entry);
		}

		ImGuiListClipper clipper;
		clipper.Begin(static_cast<int>(visible.size()));
		while (clipper.Step())
		{
			for (int row = clipper.DisplayStart; row < clipper.DisplayEnd; ++row)
			{
				const ConsoleEntry& entry = *visible[static_cast<std::size_t>(row)];
				ImU32 color = ImGui::GetColorU32(ImGuiCol_Text);
				if (entry.Level == LogLevel::Error)
					color = Theme::Error;
				else if (entry.Level == LogLevel::Warn)
					color = Theme::Warning;
				else if (entry.Level == LogLevel::Trace)
					color = Theme::TextMuted;

				ImGui::PushID(row);
				ImGui::TextDisabled("%7.1fs", entry.Time);
				ImGui::SameLine();
				ImGui::PushStyleColor(ImGuiCol_Text, color);
				if (entry.Count > 1)
					ImGui::Text("%s  (x%d)", entry.Text.c_str(), entry.Count);
				else
					ImGui::TextUnformatted(entry.Text.c_str());
				ImGui::PopStyleColor();
				if (ImGui::BeginPopupContextItem("##copy"))
				{
					if (ImGui::MenuItem("Copy"))
						ImGui::SetClipboardText(entry.Text.c_str());
					ImGui::EndPopup();
				}
				ImGui::PopID();
			}
		}

		if (mono != nullptr)
			ImGui::PopFont();
		if (m_ConsoleAutoScroll && console.Revision() != m_ConsoleRevision)
			ImGui::SetScrollHereY(1.0f);
		m_ConsoleRevision = console.Revision();
		ImGui::EndChild();
		ImGui::End();
	}

	// ------------------------------------------------------------------------------------------------
	// Script editor

	void EditorInterface::DrawScriptEditor(EditorSession& session)
	{
		if (!ImGui::Begin("Script Editor", &m_ShowScripts))
		{
			ImGui::End();
			return;
		}

		if (m_Scripts.empty())
		{
			ImGui::TextDisabled("Open a .lua file from the Content panel, or use Edit Script on a Script component.");
			ImGui::TextDisabled("Scripts reload when you press Play. You can also edit them in any external editor.");
			ImGui::End();
			return;
		}

		const bool focused = ImGui::IsWindowFocused(ImGuiFocusedFlags_ChildWindows);
		if (ImGui::BeginTabBar("##scripts", ImGuiTabBarFlags_AutoSelectNewTabs | ImGuiTabBarFlags_FittingPolicyScroll))
		{
			for (std::size_t index = 0; index < m_Scripts.size(); ++index)
			{
				ScriptDocument& document = m_Scripts[index];
				const bool dirty = document.Text != document.Saved;
				const std::string label =
					document.Path.filename().string() + (dirty ? " *" : "") + "###" + PathToUtf8(document.Path);
				ImGuiTabItemFlags flags = dirty ? ImGuiTabItemFlags_UnsavedDocument : ImGuiTabItemFlags_None;
				if (m_FocusScript == static_cast<int>(index))
				{
					flags |= ImGuiTabItemFlags_SetSelected;
					m_FocusScript = -1;
				}
				if (!ImGui::BeginTabItem(label.c_str(), &document.Open, flags))
					continue;

				const auto save = [&]()
				{
					if (WriteText(document.Path, document.Text))
					{
						document.Saved = document.Text;
						if (!session.IsPlaying())
							session.ReloadScriptFiles();
						Status("Saved " + document.Path.filename().string());
					}
					else
						Status("Could not save " + PathToUtf8(document.Path), true);
				};

				if (ImGui::Button("Save"))
					save();
				ImGui::SameLine();
				ImGui::BeginDisabled(!dirty);
				if (ImGui::Button("Revert"))
					document.Text = document.Saved;
				ImGui::EndDisabled();
				ImGui::SameLine();
				if (ImGui::Button("Open Externally"))
					OpenExternally(document.Path);
				ImGui::SameLine();
				ImGui::TextDisabled("Ctrl+S saves. Play reloads scripts.");

				const std::string& scriptError = session.GetScene().GetLastScriptError();
				const float errorHeight = scriptError.empty() ? 0.0f : ImGui::GetTextLineHeightWithSpacing() * 2.5f;
				ImFont* mono = m_Services.ImGui != nullptr ? m_Services.ImGui->GetFont(FontRole::Monospace) : nullptr;
				if (mono != nullptr)
					ImGui::PushFont(mono, 0.0f);
				ImGui::InputTextMultiline("##source", &document.Text,
										  ImVec2(-FLT_MIN, ImGui::GetContentRegionAvail().y - errorHeight),
										  ImGuiInputTextFlags_AllowTabInput);
				if (mono != nullptr)
					ImGui::PopFont();
				if (!scriptError.empty())
				{
					ImGui::PushStyleColor(ImGuiCol_Text, Theme::Error);
					ImGui::TextWrapped("%s", scriptError.c_str());
					ImGui::PopStyleColor();
				}

				if (focused && ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiKey_S, ImGuiInputFlags_None))
					save();
				ImGui::EndTabItem();
			}
			ImGui::EndTabBar();
		}

		m_Scripts.erase(std::remove_if(m_Scripts.begin(), m_Scripts.end(),
									   [](const ScriptDocument& document) { return !document.Open; }),
						m_Scripts.end());
		ImGui::End();
	}

} // namespace Tension::Editor
