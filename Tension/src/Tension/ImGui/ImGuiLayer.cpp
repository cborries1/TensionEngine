#include "Tension/ImGui/ImGuiLayer.h"

#include "Tension/Platform/Window.h"
#include "Tension/Renderer/GraphicsContext.h"

#include <ImGuizmo.h>
#include <imgui.h>
#include <imgui_impl_glfw.h>

#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>

#include <cstddef>

namespace Tension::Embedded
{
	extern const unsigned char Font_Roboto[];
	extern const std::size_t Font_RobotoSize;
	extern const unsigned char Font_Cousine[];
	extern const std::size_t Font_CousineSize;
} // namespace Tension::Embedded

namespace Tension
{

	ImGuiLayer::ImGuiLayer(Window& window, GraphicsContext& graphics) : m_Window(window), m_Graphics(graphics) {}

	ImGuiLayer::~ImGuiLayer()
	{
		if (ImGui::GetCurrentContext() == nullptr)
			return;

		if (m_FrameOpen)
			ImGui::EndFrame();
		if (m_Renderer != nullptr)
			m_Renderer->Shutdown();
		m_Renderer.reset();
		if (m_PlatformReady)
			ImGui_ImplGlfw_Shutdown();
		ImGui::DestroyContext();
	}

	bool ImGuiLayer::Initialize(bool docking, const std::string& iniPath, std::string& error)
	{
		IMGUI_CHECKVERSION();
		ImGui::CreateContext();
		ImGuiIO& io = ImGui::GetIO();
		io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
		if (docking)
			io.ConfigFlags |= ImGuiConfigFlags_DockingEnable;
		m_IniPath = iniPath;
		io.IniFilename = m_IniPath.empty() ? nullptr : m_IniPath.c_str();

		auto* handle = static_cast<GLFWwindow*>(m_Window.GetNativeHandle());
		if (!ImGui_ImplGlfw_InitForOther(handle, true))
		{
			error = "Dear ImGui GLFW backend failed to initialize";
			return false;
		}
		m_PlatformReady = true;

		m_Renderer = std::make_unique<ImGuiRenderer>(m_Graphics.GetDevice());
		if (!m_Renderer->Initialize(error))
			return false;

		float scaleX = 1.0f;
		float scaleY = 1.0f;
		glfwGetWindowContentScale(handle, &scaleX, &scaleY);
		// On macOS the framebuffer already carries the Retina factor, so only the remainder is applied.
		m_DpiScale = scaleX / m_Window.GetContentScale();
		if (m_DpiScale <= 0.0f)
			m_DpiScale = 1.0f;

		ImFontConfig config;
		config.FontDataOwnedByAtlas = false;
		config.OversampleH = 2;
		m_Regular = io.Fonts->AddFontFromMemoryTTF(const_cast<unsigned char*>(Embedded::Font_Roboto),
												   static_cast<int>(Embedded::Font_RobotoSize), 15.0f, &config);
		m_Monospace = io.Fonts->AddFontFromMemoryTTF(const_cast<unsigned char*>(Embedded::Font_Cousine),
													 static_cast<int>(Embedded::Font_CousineSize), 14.0f, &config);
		if (m_Regular == nullptr || m_Monospace == nullptr)
		{
			error = "Embedded fonts failed to load";
			return false;
		}
		io.FontDefault = m_Regular;

		ImGuiStyle& style = ImGui::GetStyle();
		ImGui::StyleColorsDark(&style);
		style.ScaleAllSizes(m_DpiScale);
		style.FontScaleDpi = m_DpiScale;
		return true;
	}

	void ImGuiLayer::BeginFrame()
	{
		ImGui_ImplGlfw_NewFrame();
		ImGui::NewFrame();
		ImGuizmo::BeginFrame();
		m_FrameOpen = true;
	}

	void ImGuiLayer::EndFrame(nvrhi::IFramebuffer* framebuffer)
	{
		if (!m_FrameOpen)
			return;
		m_FrameOpen = false;

		ImGui::Render();
		if (framebuffer != nullptr)
			m_Renderer->Render(ImGui::GetDrawData(), framebuffer);
	}

	ImFont* ImGuiLayer::GetFont(FontRole role) const
	{
		return role == FontRole::Monospace ? m_Monospace : m_Regular;
	}

} // namespace Tension
