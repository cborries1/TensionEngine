#include <doctest/doctest.h>

#include "EditorConsole.h"
#include "EditorInterface.h"
#include "EditorSession.h"
#include "EditorTheme.h"
#include "EditorWidgets.h"

#include <ImGuizmo.h>
#include <imgui.h>
#include <imgui_internal.h>

#include <filesystem>
#include <string>

namespace
{

	// A Dear ImGui context with no window and no GPU. The renderer flag lets the font atlas build
	// lazily, the way the NVRHI backend does.
	class HeadlessImGui
	{
	public:
		HeadlessImGui()
		{
			ImGui::CreateContext();
			ImGuiIO& io = ImGui::GetIO();
			io.IniFilename = nullptr;
			io.ConfigFlags |= ImGuiConfigFlags_DockingEnable;
			io.BackendFlags |= ImGuiBackendFlags_RendererHasTextures;
			io.DisplaySize = ImVec2(1600.0f, 900.0f);
			io.DeltaTime = 1.0f / 60.0f;
		}

		~HeadlessImGui()
		{
			ImGui::DestroyContext();
		}

		HeadlessImGui(const HeadlessImGui&) = delete;
		HeadlessImGui& operator=(const HeadlessImGui&) = delete;

		void Frame(Tension::Editor::EditorInterface& editor, Tension::Editor::EditorSession& session,
				   Tension::Editor::EditorServices& services)
		{
			ImGui::NewFrame();
			ImGuizmo::BeginFrame();
			editor.Draw(session, services);
			ImGui::Render();
			// Mark atlas uploads done, as a renderer backend would.
			for (ImTextureData* texture : ImGui::GetPlatformIO().Textures)
			{
				if (texture->Status == ImTextureStatus_WantCreate || texture->Status == ImTextureStatus_WantUpdates)
				{
					texture->SetTexID(static_cast<ImTextureID>(1));
					texture->SetStatus(ImTextureStatus_OK);
				}
				else if (texture->Status == ImTextureStatus_WantDestroy)
				{
					texture->SetTexID(ImTextureID_Invalid);
					texture->SetStatus(ImTextureStatus_Destroyed);
				}
			}
		}
	};

	// One entity carrying every component the inspector can show.
	void BuildEveryComponent(Tension::Editor::EditorSession& session)
	{
		REQUIRE(session.CreateShape(Tension::PrimitiveShape::Cube));
		REQUIRE(session.AddRigidBody(Tension::BodyType::Dynamic));
		REQUIRE(session.SetSphereCollider(Tension::SphereColliderComponent{}));
		REQUIRE(session.SetCapsuleCollider(Tension::CapsuleColliderComponent{}));
		REQUIRE(session.SetMaterial(Tension::MaterialComponent{}));
		REQUIRE(session.SetScript("function OnUpdate(dt) end", std::string("inline")));
		REQUIRE(session.SetCamera(Tension::CameraComponent{}));
		REQUIRE(session.SetLight(Tension::DirectionalLightComponent{}));
		REQUIRE(session.SetPointLight(Tension::PointLightComponent{}));
		REQUIRE(session.SetSpotLight(Tension::SpotLightComponent{}));
		const Tension::Entity child = session.CreateEntity("Child");
		REQUIRE(child);
		REQUIRE(session.SetParent(child, session.GetScene().FindEntity("Cube")));
		REQUIRE(session.CreatePrefab("Template"));
		REQUIRE(session.Select(session.GetScene().FindEntity("Cube")));
	}

} // namespace

TEST_CASE("The editor interface draws every panel for a scene with every component")
{
	HeadlessImGui context;
	Tension::Editor::EditorSession session;
	BuildEveryComponent(session);

	Tension::Editor::EditorConsole console;
	console.Push(Tension::LogLevel::Info, "hello");
	console.Push(Tension::LogLevel::Warn, "careful");
	console.Push(Tension::LogLevel::Error, "broken");

	Tension::Editor::EditorServices services;
	services.Console = &console;
	services.GraphicsStatus = "No GPU in this test";
	Tension::Editor::EditorInterface editor;
	editor.Initialize(services, false);

	for (int frame = 0; frame < 4; ++frame)
		context.Frame(editor, session, services);

	for (const char* name :
		 {"Viewport", "Hierarchy", "Inspector", "Scene Settings", "Content", "Console", "Script Editor"})
	{
		INFO(name);
		ImGuiWindow* window = ImGui::FindWindowByName(name);
		REQUIRE(window != nullptr);
		CHECK(window->DockId != 0);
	}

	// Drawing the interface never edits the scene.
	CHECK_FALSE(session.CanRedo());
	CHECK(session.GetScene().FindEntity("Cube"));
	CHECK(session.GetScene().HasComponent<Tension::SpotLightComponent>(session.GetSelection()));
}

TEST_CASE("The editor interface keeps drawing through play and gives the game no input without focus")
{
	HeadlessImGui context;
	Tension::Editor::EditorSession session;
	REQUIRE(session.CreateShape(Tension::PrimitiveShape::Cube));
	REQUIRE(session.SetScript(R"lua(
function OnUpdate(dt)
	Tension.DrawText("Hello", 10, 10)
end
)lua"));

	Tension::Editor::EditorConsole console;
	Tension::Editor::EditorServices services;
	services.Console = &console;
	Tension::Editor::EditorInterface editor;
	editor.Initialize(services, false);
	context.Frame(editor, session, services);

	REQUIRE(session.EnterPlay());
	session.SetPlayInput(&editor.GetGameInput(), editor.GetGameViewSize());
	session.Tick(Tension::Timestep(1.0f / 60.0f));
	session.Tick(Tension::Timestep(1.0f / 60.0f));
	CHECK(session.GetScene().GetUiCommands().size() == 1);
	context.Frame(editor, session, services);
	CHECK_FALSE(editor.GetGameInput().IsKeyDown(Tension::Key::Space));
	CHECK(editor.GetGameViewSize().x >= 1.0f);
	CHECK(session.StopPlay());
	context.Frame(editor, session, services);
}

TEST_CASE("Closing with unsaved changes asks first")
{
	HeadlessImGui context;
	Tension::Editor::EditorSession session;
	Tension::Editor::EditorConsole console;
	Tension::Editor::EditorServices services;
	services.Console = &console;
	Tension::Editor::EditorInterface editor;
	editor.Initialize(services, false);

	CHECK(editor.RequestClose(session));
	REQUIRE(session.CreateEntity("Unsaved"));
	CHECK(session.IsDirty());
	CHECK_FALSE(editor.RequestClose(session));
	context.Frame(editor, session, services);
	// The prompt is the one open popup after the frame.
	const ImGuiContext& state = *ImGui::GetCurrentContext();
	REQUIRE(state.OpenPopupStack.Size == 1);
	REQUIRE(state.OpenPopupStack[0].Window != nullptr);
	CHECK(std::string(state.OpenPopupStack[0].Window->Name).starts_with("Unsaved Changes"));
	CHECK_FALSE(editor.IsExitConfirmed());
}

TEST_CASE("Asset kinds come from file extensions")
{
	using Tension::Editor::AssetKind;
	using Tension::Editor::ClassifyAsset;
	CHECK(ClassifyAsset("level.tscene") == AssetKind::Scene);
	CHECK(ClassifyAsset("ship.GLB") == AssetKind::Mesh);
	CHECK(ClassifyAsset("ship.gltf") == AssetKind::Mesh);
	CHECK(ClassifyAsset("player.lua") == AssetKind::Script);
	CHECK(ClassifyAsset("wood.JPG") == AssetKind::Image);
	CHECK(ClassifyAsset("wood.png") == AssetKind::Image);
	CHECK(ClassifyAsset("studio.hdr") == AssetKind::Environment);
	CHECK(ClassifyAsset("jump.ogg") == AssetKind::Sound);
	CHECK(ClassifyAsset("notes.txt") == AssetKind::Other);
	CHECK(ClassifyAsset(std::filesystem::temp_directory_path()) == AssetKind::Directory);

	const std::filesystem::path path = Tension::Editor::PathFromUtf8("caf\xc3\xa9/sc\xc3\xa8ne.tscene");
	CHECK(Tension::Editor::PathToUtf8(path) == "caf\xc3\xa9/sc\xc3\xa8ne.tscene");
}
