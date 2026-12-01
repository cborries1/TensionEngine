#pragma once

#include "Tension/ImGui/ImGuiRenderer.h"

#include <memory>
#include <string>

struct ImFont;

namespace Tension
{

	class GraphicsContext;
	class Window;

	enum class FontRole
	{
		Regular,
		Monospace
	};

	// Owns the Dear ImGui context for an application window: the GLFW platform backend,
	// the NVRHI renderer, and the embedded Roboto and Cousine fonts.
	class ImGuiLayer
	{
	public:
		ImGuiLayer(Window& window, GraphicsContext& graphics);
		~ImGuiLayer();

		ImGuiLayer(const ImGuiLayer&) = delete;
		ImGuiLayer& operator=(const ImGuiLayer&) = delete;

		// iniPath stores window layout. An empty path keeps layout in memory only.
		bool Initialize(bool docking, const std::string& iniPath, std::string& error);

		void BeginFrame();
		// Ends the ImGui frame and draws it into the framebuffer.
		void EndFrame(nvrhi::IFramebuffer* framebuffer);

		ImFont* GetFont(FontRole role) const;
		float GetDpiScale() const
		{
			return m_DpiScale;
		}

	private:
		Window& m_Window;
		GraphicsContext& m_Graphics;
		std::unique_ptr<ImGuiRenderer> m_Renderer;
		std::string m_IniPath;
		ImFont* m_Regular = nullptr;
		ImFont* m_Monospace = nullptr;
		float m_DpiScale = 1.0f;
		bool m_PlatformReady = false;
		bool m_FrameOpen = false;
	};

} // namespace Tension
