#pragma once

#include "Tension/Renderer/Camera.h"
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

	// The editor view of a scene. It keeps the selection and calls MeshGizmo to move that entity.
	// Rays are in world space. The axis length and pick radius are MeshGizmo's defaults.
	// A window, when the host has one, only supplies the viewport size. Pointer input is not read here.
	class EditorViewport
	{
	public:
		EditorViewport();

		void SetSize(std::uint32_t width, std::uint32_t height);
		void SetAssetRoot(const std::filesystem::path& root);

		std::uint32_t GetWidth() const
		{
			return m_Width;
		}
		std::uint32_t GetHeight() const
		{
			return m_Height;
		}

		void Select(Entity entity);
		void ClearSelection();
		Entity GetSelection() const
		{
			return m_Selection;
		}

		std::optional<GizmoHit> PickTranslate(const Scene& scene, const GizmoRay& ray) const;
		bool Translate(Scene& scene, const GizmoRay& start, const GizmoRay& current, std::string& error);

		RenderWorld BuildRenderWorld(const Scene& scene, MeshLibrary& meshes, std::string& error) const;

	private:
		std::filesystem::path Resolve(const std::filesystem::path& path) const;

		Camera m_Camera;
		Entity m_Selection;
		std::filesystem::path m_AssetRoot;
		std::uint32_t m_Width = 1280;
		std::uint32_t m_Height = 720;
	};

} // namespace Tension::Editor
