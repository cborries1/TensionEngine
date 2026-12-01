#pragma once

#include "Tension/Renderer/Bounds.h"
#include "Tension/Renderer/Camera.h"
#include "Tension/Renderer/MeshLibrary.h"
#include "Tension/Scene/Scene.h"

#include <cstdint>
#include <filesystem>
#include <optional>

namespace Tension::Editor
{

	enum class GizmoTool : std::uint8_t
	{
		Translate,
		Rotate,
		Scale
	};

	enum class GizmoSpace : std::uint8_t
	{
		World,
		Local
	};

	struct ViewportRay
	{
		Vector3 Origin{0.0f};
		Vector3 Direction{0.0f, 0.0f, -1.0f};
	};

	struct GizmoSnap
	{
		bool Enabled = false;
		float Translate = 0.5f;
		float RotateDegrees = 15.0f;
		float Scale = 0.1f;
	};

	// The editor's view of a scene: an orbit and fly camera, the selection, and the gizmo settings.
	// Pointer positions are viewport pixels from the top-left. It does not read a window.
	class EditorViewport
	{
	public:
		EditorViewport();

		void SetSize(std::uint32_t width, std::uint32_t height);
		std::uint32_t GetWidth() const
		{
			return m_Width;
		}
		std::uint32_t GetHeight() const
		{
			return m_Height;
		}
		void SetAssetRoot(const std::filesystem::path& root);

		// The editor camera. While a play camera is set, the view uses it instead.
		const Camera& GetCamera() const
		{
			return m_Camera;
		}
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

		// Orbit turns around the pivot, pan slides the pivot in the view plane, zoom moves toward it.
		// Look turns the camera in place, and Fly moves the eye along its own axes.
		void Orbit(float deltaX, float deltaY);
		void Pan(float deltaX, float deltaY);
		void Zoom(float steps);
		void Look(float deltaX, float deltaY);
		// direction is camera-relative: x right, y up, z forward.
		void Fly(Vector3 direction, float seconds, bool fast);
		void LookFrom(Vector3 eye, Vector3 target);
		Vector3 GetPivot() const
		{
			return m_Pivot;
		}
		float GetDistance() const
		{
			return m_Distance;
		}
		float GetFlySpeed() const
		{
			return m_FlySpeed;
		}
		void SetFlySpeed(float speed);

		void Select(Entity entity);
		void ClearSelection();
		Entity GetSelection() const
		{
			return m_Selection;
		}

		GizmoTool GetTool() const
		{
			return m_Tool;
		}
		void SetTool(GizmoTool tool)
		{
			m_Tool = tool;
		}
		GizmoSpace GetSpace() const
		{
			return m_Space;
		}
		void SetSpace(GizmoSpace space)
		{
			m_Space = space;
		}
		GizmoSnap& GetSnap()
		{
			return m_Snap;
		}
		const GizmoSnap& GetSnap() const
		{
			return m_Snap;
		}

		// World bounds of an entity and its descendants. An entity with no mesh gets a small box.
		Bounds WorldBounds(const Scene& scene, MeshLibrary& meshes, Entity entity) const;
		// Moves the pivot to the selection and backs off so it fills about half the view.
		void FrameSelection(const Scene& scene, MeshLibrary& meshes);

		ViewportRay RayAt(float x, float y) const;
		// The nearest entity under the ray. Meshes are tested per triangle. Lights and cameras
		// without a mesh are picked by a small sphere around their position. Prefabs are skipped.
		std::optional<Entity> Pick(const Scene& scene, MeshLibrary& meshes, const ViewportRay& ray) const;

	private:
		void UpdateCamera();
		const Mesh* MeshFor(const Scene& scene, MeshLibrary& meshes, Entity entity) const;

		Camera m_Camera;
		std::optional<Camera> m_PlayCamera;
		Entity m_Selection;
		std::filesystem::path m_AssetRoot;
		std::uint32_t m_Width = 1280;
		std::uint32_t m_Height = 720;
		GizmoTool m_Tool = GizmoTool::Translate;
		GizmoSpace m_Space = GizmoSpace::World;
		GizmoSnap m_Snap;
		Vector3 m_Pivot{0.0f};
		float m_Yaw = 0.0f;
		float m_Pitch = 0.0f;
		float m_Distance = 10.0f;
		float m_FlySpeed = 6.0f;
	};

} // namespace Tension::Editor
