#pragma once

#include "Tension/Renderer/Camera.h"
#include "Tension/Renderer/EnvironmentLibrary.h"
#include "Tension/Renderer/MeshGizmo.h"
#include "Tension/Renderer/MeshLibrary.h"
#include "Tension/Renderer/RenderWorld.h"
#include "Tension/Scene/Scene.h"

#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>

namespace Tension::Editor
{

	enum class ViewportTool
	{
		Translate,
		Rotate,
		Scale
	};

	// Pointer samples are viewport pixels. The origin is the top left. The viewport does not read a window.
	struct ViewportPointer
	{
		float X = 0.0f;
		float Y = 0.0f;
		bool LeftDown = false;
		bool RightDown = false;
		bool MiddleDown = false;
		bool LeftPressed = false;
		bool RightPressed = false;
		bool MiddlePressed = false;
		float Scroll = 0.0f;
	};

	struct ViewportAction
	{
		bool CameraMoved = false;
		bool SelectionChanged = false;
		bool TransformChanged = false;
	};

	// The editor view of a scene. It keeps the camera, the selection, and the active gizmo tool.
	// Rays are in world space. Gizmo axes are world axes, and their length scales with camera distance.
	// Translate, rotate, and scale keep descendants attached to the selection.
	class EditorViewport
	{
	public:
		EditorViewport();

		void SetSize(std::uint32_t width, std::uint32_t height);
		void SetAssetRoot(const std::filesystem::path& root);
		void SetTool(ViewportTool tool);
		ViewportTool GetTool() const
		{
			return m_Tool;
		}

		std::uint32_t GetWidth() const
		{
			return m_Width;
		}
		std::uint32_t GetHeight() const
		{
			return m_Height;
		}

		const Camera& GetCamera() const
		{
			return m_Camera;
		}

		// While set, the picture and pointer rays use this camera instead of the editor camera.
		void SetPlayCamera(const Camera& camera);
		void ClearPlayCamera();
		bool HasPlayCamera() const
		{
			return m_PlayCamera.has_value();
		}
		const Camera& GetViewCamera() const
		{
			return m_PlayCamera.has_value() ? *m_PlayCamera : m_Camera;
		}

		Vector3 GetPivot() const
		{
			return m_Pivot;
		}

		void Select(Entity entity);
		void ClearSelection();
		Entity GetSelection() const
		{
			return m_Selection;
		}

		float GizmoLength(const Scene& scene) const;
		Bounds WorldBounds(const Scene& scene, MeshLibrary& meshes, Entity entity) const;
		void FrameSelection(const Scene& scene, MeshLibrary& meshes);
		GizmoRay PointerRay(float x, float y) const;

		std::optional<GizmoHit> PickTranslate(const Scene& scene, const GizmoRay& ray) const;
		bool Translate(Scene& scene, const GizmoRay& start, const GizmoRay& current, std::string& error);

		// allowEdit is false while the session is playing. Camera navigation and selection still run.
		ViewportAction ApplyPointer(Scene& scene, MeshLibrary& meshes, const ViewportPointer& pointer, bool allowEdit);

		RenderWorld BuildRenderWorld(const Scene& scene, MeshLibrary& meshes, EnvironmentLibrary& environments,
									 std::string& error) const;

	private:
		enum class ViewportDrag
		{
			None,
			Translate,
			Rotate,
			Scale,
			Orbit,
			Pan
		};

		void UpdateCamera();
		bool BeginGizmoDrag(const Scene& scene, const GizmoRay& ray);
		bool ApplyGizmoDrag(Scene& scene, const GizmoRay& ray);
		bool OrbitTo(float x, float y);
		bool PanTo(float x, float y);
		std::filesystem::path Resolve(const std::filesystem::path& path) const;
		std::optional<Entity> PickEntity(const Scene& scene, MeshLibrary& meshes, const GizmoRay& ray) const;

		Camera m_Camera;
		std::optional<Camera> m_PlayCamera;
		Entity m_Selection;
		std::filesystem::path m_AssetRoot;
		std::uint32_t m_Width = 1280;
		std::uint32_t m_Height = 720;
		ViewportTool m_Tool = ViewportTool::Translate;
		ViewportDrag m_Drag = ViewportDrag::None;
		Vector3 m_Pivot{0.0f};
		float m_Yaw = 0.0f;
		float m_Pitch = 0.0f;
		float m_Distance = 1.0f;
		float m_LastPointerX = 0.0f;
		float m_LastPointerY = 0.0f;
		GizmoAxis m_GrabAxis = GizmoAxis::X;
		GizmoRay m_GrabRay{};
		Vector3 m_GrabTranslation{0.0f};
		Quaternion m_GrabRotation{1.0f, 0.0f, 0.0f, 0.0f};
		Vector3 m_GrabScale{1.0f};
	};

} // namespace Tension::Editor
