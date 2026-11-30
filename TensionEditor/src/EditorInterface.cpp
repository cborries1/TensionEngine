#include "EditorInterface.h"

#include "ViewportPicture.h"

#include "Tension/Core/Application.h"
#include "Tension/Core/Log.h"
#include "Tension/Platform/Window.h"

#include <imgui.h>
#include <imgui_internal.h>
#include <imgui_stdlib.h>

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <optional>

namespace Tension::Editor
{

	namespace
	{

		ImTextureID ToTextureId(const GuiTexture* texture)
		{
			return static_cast<ImTextureID>(reinterpret_cast<std::uintptr_t>(texture));
		}

		const GuiTexture* FromTextureId(ImTextureID id)
		{
			return reinterpret_cast<const GuiTexture*>(static_cast<std::uintptr_t>(id));
		}

		ImGuiKey ToImGuiKey(WindowKey key)
		{
			switch (key)
			{
				case WindowKey::A:
					return ImGuiKey_A;
				case WindowKey::B:
					return ImGuiKey_B;
				case WindowKey::C:
					return ImGuiKey_C;
				case WindowKey::D:
					return ImGuiKey_D;
				case WindowKey::E:
					return ImGuiKey_E;
				case WindowKey::F:
					return ImGuiKey_F;
				case WindowKey::G:
					return ImGuiKey_G;
				case WindowKey::H:
					return ImGuiKey_H;
				case WindowKey::I:
					return ImGuiKey_I;
				case WindowKey::J:
					return ImGuiKey_J;
				case WindowKey::K:
					return ImGuiKey_K;
				case WindowKey::L:
					return ImGuiKey_L;
				case WindowKey::M:
					return ImGuiKey_M;
				case WindowKey::N:
					return ImGuiKey_N;
				case WindowKey::O:
					return ImGuiKey_O;
				case WindowKey::P:
					return ImGuiKey_P;
				case WindowKey::Q:
					return ImGuiKey_Q;
				case WindowKey::R:
					return ImGuiKey_R;
				case WindowKey::S:
					return ImGuiKey_S;
				case WindowKey::T:
					return ImGuiKey_T;
				case WindowKey::U:
					return ImGuiKey_U;
				case WindowKey::V:
					return ImGuiKey_V;
				case WindowKey::W:
					return ImGuiKey_W;
				case WindowKey::X:
					return ImGuiKey_X;
				case WindowKey::Y:
					return ImGuiKey_Y;
				case WindowKey::Z:
					return ImGuiKey_Z;
				case WindowKey::Digit0:
					return ImGuiKey_0;
				case WindowKey::Digit1:
					return ImGuiKey_1;
				case WindowKey::Digit2:
					return ImGuiKey_2;
				case WindowKey::Digit3:
					return ImGuiKey_3;
				case WindowKey::Digit4:
					return ImGuiKey_4;
				case WindowKey::Digit5:
					return ImGuiKey_5;
				case WindowKey::Digit6:
					return ImGuiKey_6;
				case WindowKey::Digit7:
					return ImGuiKey_7;
				case WindowKey::Digit8:
					return ImGuiKey_8;
				case WindowKey::Digit9:
					return ImGuiKey_9;
				case WindowKey::Space:
					return ImGuiKey_Space;
				case WindowKey::Apostrophe:
					return ImGuiKey_Apostrophe;
				case WindowKey::Comma:
					return ImGuiKey_Comma;
				case WindowKey::Minus:
					return ImGuiKey_Minus;
				case WindowKey::Period:
					return ImGuiKey_Period;
				case WindowKey::Slash:
					return ImGuiKey_Slash;
				case WindowKey::Semicolon:
					return ImGuiKey_Semicolon;
				case WindowKey::Equal:
					return ImGuiKey_Equal;
				case WindowKey::LeftBracket:
					return ImGuiKey_LeftBracket;
				case WindowKey::Backslash:
					return ImGuiKey_Backslash;
				case WindowKey::RightBracket:
					return ImGuiKey_RightBracket;
				case WindowKey::GraveAccent:
					return ImGuiKey_GraveAccent;
				case WindowKey::Escape:
					return ImGuiKey_Escape;
				case WindowKey::Enter:
					return ImGuiKey_Enter;
				case WindowKey::Tab:
					return ImGuiKey_Tab;
				case WindowKey::Backspace:
					return ImGuiKey_Backspace;
				case WindowKey::Insert:
					return ImGuiKey_Insert;
				case WindowKey::Delete:
					return ImGuiKey_Delete;
				case WindowKey::Right:
					return ImGuiKey_RightArrow;
				case WindowKey::Left:
					return ImGuiKey_LeftArrow;
				case WindowKey::Down:
					return ImGuiKey_DownArrow;
				case WindowKey::Up:
					return ImGuiKey_UpArrow;
				case WindowKey::PageUp:
					return ImGuiKey_PageUp;
				case WindowKey::PageDown:
					return ImGuiKey_PageDown;
				case WindowKey::Home:
					return ImGuiKey_Home;
				case WindowKey::End:
					return ImGuiKey_End;
				case WindowKey::CapsLock:
					return ImGuiKey_CapsLock;
				case WindowKey::LeftShift:
					return ImGuiKey_LeftShift;
				case WindowKey::LeftControl:
					return ImGuiKey_LeftCtrl;
				case WindowKey::LeftAlt:
					return ImGuiKey_LeftAlt;
				case WindowKey::LeftSuper:
					return ImGuiKey_LeftSuper;
				case WindowKey::RightShift:
					return ImGuiKey_RightShift;
				case WindowKey::RightControl:
					return ImGuiKey_RightCtrl;
				case WindowKey::RightAlt:
					return ImGuiKey_RightAlt;
				case WindowKey::RightSuper:
					return ImGuiKey_RightSuper;
				default:
					return ImGuiKey_None;
			}
		}

		int ToImGuiButton(WindowMouseButton button)
		{
			switch (button)
			{
				case WindowMouseButton::Right:
					return ImGuiMouseButton_Right;
				case WindowMouseButton::Middle:
					return ImGuiMouseButton_Middle;
				default:
					return ImGuiMouseButton_Left;
			}
		}

		GuiDrawList FromImGui(const ImDrawData* data)
		{
			GuiDrawList list;
			if (data == nullptr)
				return list;

			list.Vertices.reserve(static_cast<std::size_t>(std::max(0, data->TotalVtxCount)));
			list.Indices.reserve(static_cast<std::size_t>(std::max(0, data->TotalIdxCount)));
			const ImVec2 origin = data->DisplayPos;
			const ImVec2 scale = data->FramebufferScale;
			for (int listIndex = 0; listIndex < data->CmdListsCount; ++listIndex)
			{
				const ImDrawList* draw = data->CmdLists[listIndex];
				const auto vertexBase = static_cast<std::uint32_t>(list.Vertices.size());
				const auto indexBase = static_cast<std::uint32_t>(list.Indices.size());
				for (const ImDrawVert& vertex : draw->VtxBuffer)
				{
					GuiVertex out;
					out.X = (vertex.pos.x - origin.x) * scale.x;
					out.Y = (vertex.pos.y - origin.y) * scale.y;
					out.U = vertex.uv.x;
					out.V = vertex.uv.y;
					out.R = static_cast<std::uint8_t>((vertex.col >> IM_COL32_R_SHIFT) & 0xffu);
					out.G = static_cast<std::uint8_t>((vertex.col >> IM_COL32_G_SHIFT) & 0xffu);
					out.B = static_cast<std::uint8_t>((vertex.col >> IM_COL32_B_SHIFT) & 0xffu);
					out.A = static_cast<std::uint8_t>((vertex.col >> IM_COL32_A_SHIFT) & 0xffu);
					list.Vertices.push_back(out);
				}

				for (const ImDrawIdx index : draw->IdxBuffer)
					list.Indices.push_back(vertexBase + static_cast<std::uint32_t>(index));

				for (const ImDrawCmd& command : draw->CmdBuffer)
				{
					if (command.UserCallback != nullptr)
					{
						command.UserCallback(draw, &command);
						continue;
					}

					GuiCommand out;
					out.ClipMinX = (command.ClipRect.x - origin.x) * scale.x;
					out.ClipMinY = (command.ClipRect.y - origin.y) * scale.y;
					out.ClipMaxX = (command.ClipRect.z - origin.x) * scale.x;
					out.ClipMaxY = (command.ClipRect.w - origin.y) * scale.y;
					out.Texture = FromTextureId(command.TextureId);
					out.IndexOffset = indexBase + command.IdxOffset;
					out.IndexCount = command.ElemCount;
					out.VertexOffset = command.VtxOffset;
					list.Commands.push_back(out);
				}
			}

			return list;
		}

		std::filesystem::path ExecutablePath()
		{
#if defined(__linux__)
			std::error_code error;
			const std::filesystem::path linked = std::filesystem::read_symlink("/proc/self/exe", error);
			if (!error && !linked.empty())
				return linked;
#endif
			const ApplicationSpec& spec = Application::Get().GetSpec();
			if (spec.Argc > 0 && spec.Argv != nullptr && spec.Argv[0] != nullptr)
			{
				std::error_code error;
				return std::filesystem::absolute(spec.Argv[0], error);
			}
			return {};
		}

		std::filesystem::path GuessRuntime()
		{
			std::filesystem::path runtime =
				ExecutablePath().parent_path().parent_path() / "TensionRuntime" / "TensionRuntime";
#if defined(_WIN32)
			runtime += ".exe";
#endif
			return runtime;
		}

		bool EditedText(const char* label, std::string& text, bool multiline)
		{
			bool changed = false;
			if (multiline)
				changed = ImGui::InputTextMultiline(label, &text, ImVec2(-1.0f, 180.0f));
			else
				changed = ImGui::InputText(label, &text, ImGuiInputTextFlags_EnterReturnsTrue);
			return changed || ImGui::IsItemDeactivatedAfterEdit();
		}

		void DragVector(const char* label, Vector3 value, auto&& apply)
		{
			float fields[3] = {value.x, value.y, value.z};
			if (ImGui::DragFloat3(label, fields, 0.01f))
				apply(Vector3(fields[0], fields[1], fields[2]));
		}

		ImGuiWindowFlags PanelFlags()
		{
			return ImGuiWindowFlags_NoCollapse;
		}

		float StatusHeight()
		{
			const ImGuiStyle& style = ImGui::GetStyle();
			return ImGui::GetFrameHeight() * 2.0f + style.ItemSpacing.y + style.WindowPadding.y * 2.0f;
		}

		float ToolbarHeight()
		{
			const ImGuiStyle& style = ImGui::GetStyle();
			return ImGui::GetFrameHeight() * 2.0f + style.ItemSpacing.y + style.WindowPadding.y * 2.0f;
		}

		void SectionLabel(const char* label)
		{
			ImGui::SeparatorText(label);
		}

		AssetKind KindFor(const std::filesystem::path& path, bool directory)
		{
			if (directory)
				return AssetKind::Directory;

			const std::string extension = path.extension().string();
			if (extension == ".tscene")
				return AssetKind::Scene;
			if (extension == ".gltf" || extension == ".glb")
				return AssetKind::Mesh;
			if (extension == ".lua")
				return AssetKind::Script;
			if (extension == ".hdr" || extension == ".HDR")
				return AssetKind::Environment;
			if (extension == ".wav" || extension == ".WAV" || extension == ".mp3" || extension == ".MP3" ||
				extension == ".ogg" || extension == ".OGG" || extension == ".flac" || extension == ".FLAC")
				return AssetKind::Sound;
			return AssetKind::File;
		}

		bool NameMatches(const std::string& name, const std::string& filter)
		{
			if (filter.empty())
				return true;

			std::string lowerName = name;
			std::string lowerFilter = filter;
			const auto lower = [](std::string& text)
			{
				for (char& character : text)
					character = static_cast<char>(std::tolower(static_cast<unsigned char>(character)));
			};
			lower(lowerName);
			lower(lowerFilter);
			return lowerName.find(lowerFilter) != std::string::npos;
		}

		std::optional<std::filesystem::path> AcceptAssetPayload()
		{
			const ImGuiPayload* payload = ImGui::AcceptDragDropPayload("TENSION_ASSET");
			if (payload == nullptr || payload->Data == nullptr || payload->DataSize <= 1)
				return std::nullopt;
			return std::filesystem::path(static_cast<const char*>(payload->Data));
		}

		void RasterSize(int width, int height, int& rasterWidth, int& rasterHeight)
		{
			constexpr int maximumEdge = 480;
			const int edge = std::max(width, height);
			if (edge <= maximumEdge)
			{
				rasterWidth = std::max(1, width);
				rasterHeight = std::max(1, height);
				return;
			}

			const float scale = static_cast<float>(maximumEdge) / static_cast<float>(edge);
			rasterWidth = std::max(1, static_cast<int>(std::lround(static_cast<float>(width) * scale)));
			rasterHeight = std::max(1, static_cast<int>(std::lround(static_cast<float>(height) * scale)));
		}

	} // namespace

	EditorInterface::EditorInterface()
	{
		m_Context = ImGui::CreateContext();
		ImGui::SetCurrentContext(static_cast<ImGuiContext*>(m_Context));
		ImGuiIO& io = ImGui::GetIO();
		io.IniFilename = nullptr;
		io.LogFilename = nullptr;
		io.ConfigFlags |= ImGuiConfigFlags_DockingEnable;
		io.BackendFlags |= ImGuiBackendFlags_RendererHasVtxOffset;
		ImGui::StyleColorsDark();
		ImGuiStyle& style = ImGui::GetStyle();
		style.ScaleAllSizes(1.2f);
		io.FontGlobalScale = 1.2f;
		style.WindowRounding = 0.0f;
		style.FrameRounding = 4.0f;
		style.GrabRounding = 3.0f;
		style.Colors[ImGuiCol_Text] = ImVec4(0.93f, 0.93f, 0.94f, 1.0f);
		style.Colors[ImGuiCol_WindowBg] = ImVec4(0.14f, 0.14f, 0.15f, 1.0f);
		style.Colors[ImGuiCol_ChildBg] = ImVec4(0.16f, 0.16f, 0.17f, 1.0f);
		style.Colors[ImGuiCol_TitleBg] = ImVec4(0.10f, 0.11f, 0.12f, 1.0f);
		style.Colors[ImGuiCol_TitleBgActive] = ImVec4(0.16f, 0.28f, 0.42f, 1.0f);
		style.Colors[ImGuiCol_Header] = ImVec4(0.20f, 0.32f, 0.46f, 1.0f);
		style.Colors[ImGuiCol_HeaderHovered] = ImVec4(0.26f, 0.40f, 0.56f, 1.0f);
		style.Colors[ImGuiCol_Button] = ImVec4(0.22f, 0.24f, 0.28f, 1.0f);
		style.Colors[ImGuiCol_ButtonHovered] = ImVec4(0.28f, 0.36f, 0.48f, 1.0f);
		style.Colors[ImGuiCol_ButtonActive] = ImVec4(0.18f, 0.40f, 0.62f, 1.0f);
		style.Colors[ImGuiCol_FrameBg] = ImVec4(0.18f, 0.18f, 0.20f, 1.0f);

		unsigned char* pixels = nullptr;
		int width = 0;
		int height = 0;
		io.Fonts->GetTexDataAsRGBA32(&pixels, &width, &height);
		if (pixels != nullptr && width > 0 && height > 0)
		{
			const std::size_t bytes = static_cast<std::size_t>(width) * static_cast<std::size_t>(height) * 4;
			m_FontPixels.assign(pixels, pixels + bytes);
			m_FontTexture.Rgba = m_FontPixels.data();
			m_FontTexture.Width = static_cast<std::uint32_t>(width);
			m_FontTexture.Height = static_cast<std::uint32_t>(height);
			io.Fonts->SetTexID(ToTextureId(&m_FontTexture));
		}
	}

	EditorInterface::~EditorInterface()
	{
		if (m_Context == nullptr)
			return;

		ImGui::SetCurrentContext(static_cast<ImGuiContext*>(m_Context));
		ImGui::DestroyContext(static_cast<ImGuiContext*>(m_Context));
		m_Context = nullptr;
	}

	void EditorInterface::SetBrowser(const std::filesystem::path& directory)
	{
		std::error_code error;
		m_BrowserDirectory = directory.empty() ? std::filesystem::current_path(error) : directory;
		if (!std::filesystem::is_directory(m_BrowserDirectory, error))
			m_BrowserDirectory = std::filesystem::current_path(error);

		m_BrowserEntries.clear();
		for (std::filesystem::directory_iterator entry(m_BrowserDirectory, error), end; !error && entry != end;
			 entry.increment(error))
		{
			if (m_BrowserEntries.size() >= 400)
				break;

			const std::string name = entry->path().filename().string();
			if (name.empty() || name[0] == '.')
				continue;

			BrowserEntry item;
			item.Name = name;
			item.Kind = KindFor(entry->path(), entry->is_directory(error));
			m_BrowserEntries.push_back(std::move(item));
		}

		std::sort(m_BrowserEntries.begin(), m_BrowserEntries.end(),
				  [](const BrowserEntry& left, const BrowserEntry& right)
				  {
					  const bool leftDirectory = left.Kind == AssetKind::Directory;
					  const bool rightDirectory = right.Kind == AssetKind::Directory;
					  if (leftDirectory != rightDirectory)
						  return leftDirectory;
					  return left.Name < right.Name;
				  });
	}

	void EditorInterface::OpenPrompt(FilePrompt prompt, const EditorSession& session)
	{
		m_Prompt = prompt;
		m_PromptError.clear();
		std::filesystem::path start = session.GetAssetRoot();
		if (!session.GetScenePath().empty())
			start = session.GetScenePath().parent_path();
		SetBrowser(start);
		m_FileName = session.GetScenePath().empty() ? "scene.tscene" : session.GetScenePath().filename().string();
		if (prompt == FilePrompt::ExportGame)
			m_RuntimePath = GuessRuntime().string();
		if (prompt == FilePrompt::ImportEnvironment)
			m_FileName = "environment.hdr";
		if (prompt == FilePrompt::ImportSound)
			m_FileName = "sound.wav";
	}

	void EditorInterface::RequestNew(EditorSession& session)
	{
		if (session.IsPlaying())
			return;
		if (session.IsDirty())
		{
			m_Prompt = FilePrompt::ConfirmNew;
			m_PromptError.clear();
			return;
		}

		if (!session.NewScene())
			m_PromptError = session.GetLastError();
	}

	void EditorInterface::RequestSave(EditorSession& session)
	{
		if (session.IsPlaying())
			return;
		if (session.GetScenePath().empty())
		{
			OpenPrompt(FilePrompt::SaveScene, session);
			return;
		}

		if (!session.Save(session.GetScenePath()))
			m_PromptError = session.GetLastError();
	}

	void EditorInterface::BeginFields()
	{
		const auto begin = [](EditedField& field)
		{
			field.WasActive = field.Active;
			field.Active = false;
			field.Drawn = false;
		};
		begin(m_Tag);
		begin(m_MeshPath);
		begin(m_ScriptName);
		begin(m_Script);
	}

	void EditorInterface::EndFields()
	{
		const auto end = [](EditedField& field)
		{
			if (!field.Drawn)
				field.Active = false;
		};
		end(m_Tag);
		end(m_MeshPath);
		end(m_ScriptName);
		end(m_Script);
	}

	void EditorInterface::Note(EditedField& field)
	{
		field.Active = field.Active || ImGui::IsItemActive();
		field.Drawn = true;
	}

	void EditorInterface::SyncFields(const EditorSession& session)
	{
		const Entity entity = session.GetSelection();
		const bool same = entity == m_FieldEntity;
		m_FieldEntity = entity;

		const Scene& scene = session.GetScene();
		std::string tag;
		std::string mesh;
		std::string scriptName;
		std::string script;
		if (scene.IsAlive(entity))
		{
			tag = scene.GetTag(entity);
			if (const MeshComponent* component = scene.TryGetComponent<MeshComponent>(entity))
				mesh = component->AssetPath;
			if (const ScriptComponent* component = scene.TryGetComponent<ScriptComponent>(entity))
			{
				scriptName = component->Name;
				script = component->Source;
			}
		}

		auto assign = [same](EditedField& field, std::string value)
		{
			if (!same || !field.WasActive)
				field.Value = std::move(value);
		};
		assign(m_Tag, std::move(tag));
		assign(m_MeshPath, std::move(mesh));
		assign(m_ScriptName, std::move(scriptName));
		assign(m_Script, std::move(script));
	}

	void EditorInterface::DrawMenus(EditorSession& session)
	{
		if (!ImGui::BeginMainMenuBar())
			return;

		if (ImGui::BeginMenu("File"))
		{
			const bool editing = !session.IsPlaying();
			if (ImGui::MenuItem("New Scene", "Ctrl+N", false, editing))
				RequestNew(session);
			if (ImGui::MenuItem("Open...", "Ctrl+O", false, editing))
				OpenPrompt(FilePrompt::OpenScene, session);
			if (ImGui::MenuItem("Save", "Ctrl+S", false, editing))
				RequestSave(session);
			if (ImGui::MenuItem("Save As...", nullptr, false, editing))
				OpenPrompt(FilePrompt::SaveScene, session);
			if (ImGui::MenuItem("Export Runtime...", nullptr, false, editing))
				OpenPrompt(FilePrompt::ExportGame, session);
			ImGui::Separator();
			if (ImGui::MenuItem("Quit"))
				Application::Get().Close();
			ImGui::EndMenu();
		}

		if (ImGui::BeginMenu("Edit"))
		{
			const bool editing = !session.IsPlaying();
			if (ImGui::MenuItem("Undo", "Ctrl+Z", false, editing && session.CanUndo()))
				session.Undo();
			if (ImGui::MenuItem("Redo", "Ctrl+Y", false, editing && session.CanRedo()))
				session.Redo();
			ImGui::Separator();
			if (ImGui::MenuItem("Duplicate", "Ctrl+D", false,
								editing && session.GetScene().IsAlive(session.GetSelection())))
				session.DuplicateSelection();
			if (ImGui::MenuItem("Delete", "Del", false, editing && session.GetScene().IsAlive(session.GetSelection())))
				session.DestroySelection();
			ImGui::EndMenu();
		}

		if (ImGui::BeginMenu("Entity"))
		{
			const bool editing = !session.IsPlaying();
			if (ImGui::MenuItem("Create Empty", nullptr, false, editing))
				session.CreateEntity("Entity");
			if (ImGui::MenuItem("Cube", nullptr, false, editing))
				session.CreateShape(PrimitiveShape::Cube);
			if (ImGui::MenuItem("Sphere", nullptr, false, editing))
				session.CreateShape(PrimitiveShape::Sphere);
			if (ImGui::MenuItem("Plane", nullptr, false, editing))
				session.CreateShape(PrimitiveShape::Plane);
			if (ImGui::MenuItem("Camera", nullptr, false, editing))
				session.CreateCamera();
			if (ImGui::MenuItem("Light", nullptr, false, editing))
				session.CreateLight();
			if (ImGui::MenuItem("Duplicate", nullptr, false,
								editing && session.GetScene().IsAlive(session.GetSelection())))
				session.DuplicateSelection();
			if (ImGui::MenuItem("Delete", nullptr, false,
								editing && session.GetScene().IsAlive(session.GetSelection())))
				session.DestroySelection();
			ImGui::EndMenu();
		}

		if (ImGui::BeginMenu("Scene"))
		{
			if (ImGui::MenuItem("Play", nullptr, false, !session.IsPlaying()))
				session.EnterPlay();
			if (ImGui::MenuItem("Stop", nullptr, false, session.IsPlaying()))
				session.StopPlay();
			ImGui::EndMenu();
		}

		ImGui::EndMainMenuBar();
	}

	void EditorInterface::DrawToolbar(EditorSession& session)
	{
		const ImGuiViewport* view = ImGui::GetMainViewport();
		const float height = ToolbarHeight();
		ImGui::SetNextWindowPos(view->WorkPos);
		ImGui::SetNextWindowSize(ImVec2(view->WorkSize.x, height));
		ImGui::SetNextWindowViewport(view->ID);
		const ImGuiWindowFlags flags = ImGuiWindowFlags_NoDocking | ImGuiWindowFlags_NoTitleBar |
									   ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove |
									   ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoCollapse;
		ImGui::Begin("Toolbar", nullptr, flags);

		ImGui::BeginDisabled(session.IsPlaying());
		if (ImGui::Button("Play"))
			session.EnterPlay();
		ImGui::SameLine();
		if (ImGui::Button("Save"))
			RequestSave(session);
		ImGui::EndDisabled();
		ImGui::SameLine();
		ImGui::BeginDisabled(!session.IsPlaying());
		if (ImGui::Button("Stop"))
			session.StopPlay();
		ImGui::EndDisabled();

		ImGui::SameLine();
		ImGui::TextUnformatted("Tool");
		ImGui::SameLine();
		const ViewportTool tool = session.GetViewport().GetTool();
		if (ImGui::RadioButton("Translate", tool == ViewportTool::Translate))
			session.GetViewport().SetTool(ViewportTool::Translate);
		ImGui::SameLine();
		if (ImGui::RadioButton("Rotate", tool == ViewportTool::Rotate))
			session.GetViewport().SetTool(ViewportTool::Rotate);
		ImGui::SameLine();
		if (ImGui::RadioButton("Scale", tool == ViewportTool::Scale))
			session.GetViewport().SetTool(ViewportTool::Scale);

		ImGui::SameLine();
		ImGui::BeginDisabled(session.IsPlaying());
		if (ImGui::Button("Duplicate"))
			session.DuplicateSelection();
		ImGui::SameLine();
		if (ImGui::Button("Delete"))
			session.DestroySelection();
		ImGui::EndDisabled();

		ImGui::BeginDisabled(session.IsPlaying());
		ImGui::TextUnformatted("Create");
		ImGui::SameLine();
		if (ImGui::Button("Empty") && session.CreateEntity("Entity"))
			session.FrameSelection();
		ImGui::SameLine();
		if (ImGui::Button("Cube") && session.CreateShape(PrimitiveShape::Cube))
			session.FrameSelection();
		ImGui::SameLine();
		if (ImGui::Button("Sphere") && session.CreateShape(PrimitiveShape::Sphere))
			session.FrameSelection();
		ImGui::SameLine();
		if (ImGui::Button("Plane") && session.CreateShape(PrimitiveShape::Plane))
			session.FrameSelection();
		ImGui::SameLine();
		if (ImGui::Button("Camera") && session.CreateCamera())
			session.FrameSelection();
		ImGui::SameLine();
		if (ImGui::Button("Light") && session.CreateLight())
			session.FrameSelection();
		ImGui::EndDisabled();

		ImGui::End();
	}

	void EditorInterface::DrawHierarchy(EditorSession& session)
	{
		ImGui::Begin("Hierarchy", nullptr, PanelFlags());

		SectionLabel("Create");
		ImGui::BeginDisabled(session.IsPlaying());
		if (ImGui::Button("Empty") && session.CreateEntity("Entity"))
			session.FrameSelection();
		ImGui::SameLine();
		if (ImGui::Button("Cube") && session.CreateShape(PrimitiveShape::Cube))
			session.FrameSelection();
		ImGui::SameLine();
		if (ImGui::Button("Sphere") && session.CreateShape(PrimitiveShape::Sphere))
			session.FrameSelection();
		ImGui::SameLine();
		if (ImGui::Button("Plane") && session.CreateShape(PrimitiveShape::Plane))
			session.FrameSelection();
		if (ImGui::Button("Camera") && session.CreateCamera())
			session.FrameSelection();
		ImGui::SameLine();
		if (ImGui::Button("Light") && session.CreateLight())
			session.FrameSelection();
		ImGui::SameLine();
		if (ImGui::Button("Duplicate"))
			session.DuplicateSelection();
		ImGui::SameLine();
		if (ImGui::Button("Delete"))
			session.DestroySelection();
		ImGui::EndDisabled();
		SectionLabel("Objects");

		const Scene& scene = session.GetScene();
		if (scene.GetEntityCount() == 0)
			ImGui::TextUnformatted("No objects. Create a cube, a sphere, or a plane.");
		for (const Entity entity : scene.GetEntities())
		{
			if (scene.GetParent(entity).IsValid())
				continue;
			DrawHierarchyNode(session, entity);
		}

		if (!session.IsPlaying() && scene.IsAlive(session.GetSelection()) && !scene.IsPrefab(session.GetSelection()))
		{
			SyncFields(session);
			if (ImGui::InputText("Name", &m_Tag.Value, ImGuiInputTextFlags_EnterReturnsTrue) ||
				ImGui::IsItemDeactivatedAfterEdit())
				session.SetTag(m_Tag.Value);
			Note(m_Tag);
		}

		ImGui::End();
	}

	void EditorInterface::DrawHierarchyNode(EditorSession& session, Entity entity)
	{
		Scene& scene = session.GetScene();
		if (!scene.IsAlive(entity))
			return;

		ImGui::PushID(static_cast<int>(entity.Index));
		const std::vector<Entity> children = scene.GetChildren(entity);
		const std::string label =
			scene.IsPrefab(entity) ? "Prefab: " + scene.GetPrefabName(entity) : scene.GetTag(entity);
		ImGuiTreeNodeFlags flags =
			ImGuiTreeNodeFlags_OpenOnArrow | ImGuiTreeNodeFlags_SpanAvailWidth | ImGuiTreeNodeFlags_DefaultOpen;
		if (children.empty())
			flags |= ImGuiTreeNodeFlags_Leaf | ImGuiTreeNodeFlags_NoTreePushOnOpen;
		if (entity == session.GetSelection())
			flags |= ImGuiTreeNodeFlags_Selected;

		const bool open = ImGui::TreeNodeEx(label.c_str(), flags);
		if (ImGui::IsItemClicked() && !ImGui::IsItemToggledOpen())
			session.Select(entity);
		if (!session.IsPlaying() && ImGui::BeginDragDropSource())
		{
			ImGui::SetDragDropPayload("TENSION_ENTITY", &entity, sizeof(Entity));
			ImGui::TextUnformatted(label.c_str());
			ImGui::EndDragDropSource();
		}
		if (!session.IsPlaying() && ImGui::BeginDragDropTarget())
		{
			if (const ImGuiPayload* payload = ImGui::AcceptDragDropPayload("TENSION_ENTITY"))
			{
				Entity dropped{};
				if (payload->DataSize == sizeof(Entity))
					std::memcpy(&dropped, payload->Data, sizeof(Entity));
				session.SetParent(dropped, entity);
			}
			if (const std::optional<std::filesystem::path> path = AcceptAssetPayload())
			{
				session.Select(entity);
				ApplyAsset(session, *path, false);
			}
			ImGui::EndDragDropTarget();
		}
		if (open && !children.empty())
		{
			for (const Entity child : children)
				DrawHierarchyNode(session, child);
			ImGui::TreePop();
		}
		ImGui::PopID();
	}

	void EditorInterface::DrawViewport(EditorSession& session)
	{
		ImGui::Begin("Viewport", nullptr, PanelFlags());

		const ViewportTool tool = session.GetViewport().GetTool();
		if (ImGui::RadioButton("Translate", tool == ViewportTool::Translate))
			session.GetViewport().SetTool(ViewportTool::Translate);
		ImGui::SameLine();
		if (ImGui::RadioButton("Rotate", tool == ViewportTool::Rotate))
			session.GetViewport().SetTool(ViewportTool::Rotate);
		ImGui::SameLine();
		if (ImGui::RadioButton("Scale", tool == ViewportTool::Scale))
			session.GetViewport().SetTool(ViewportTool::Scale);
		ImGui::SameLine();
		ImGui::TextUnformatted("Right mouse orbits. Middle mouse pans. Wheel zooms.");

		const ImVec2 origin = ImGui::GetCursorScreenPos();
		const ImVec2 available = ImGui::GetContentRegionAvail();
		const int pictureWidth = std::max(1, static_cast<int>(available.x));
		const int pictureHeight = std::max(1, static_cast<int>(available.y));
		const ImVec2 mouse = ImGui::GetIO().MousePos;
		const bool blocked = ImGui::IsPopupOpen(nullptr, ImGuiPopupFlags_AnyPopup);
		const bool inside = !blocked && mouse.x >= origin.x && mouse.y >= origin.y &&
							mouse.x < origin.x + static_cast<float>(pictureWidth) &&
							mouse.y < origin.y + static_cast<float>(pictureHeight);
		const bool pressLeft = ImGui::IsMouseClicked(ImGuiMouseButton_Left) && inside;
		const bool pressRight = ImGui::IsMouseClicked(ImGuiMouseButton_Right) && inside;
		const bool pressMiddle = ImGui::IsMouseClicked(ImGuiMouseButton_Middle) && inside;
		if (pressLeft || pressRight || pressMiddle)
			m_Dragging = true;

		ViewportPointer pointer;
		pointer.X = mouse.x - origin.x;
		pointer.Y = mouse.y - origin.y;
		pointer.LeftDown = ImGui::IsMouseDown(ImGuiMouseButton_Left);
		pointer.RightDown = ImGui::IsMouseDown(ImGuiMouseButton_Right);
		pointer.MiddleDown = ImGui::IsMouseDown(ImGuiMouseButton_Middle);
		pointer.LeftPressed = pressLeft;
		pointer.RightPressed = pressRight;
		pointer.MiddlePressed = pressMiddle;
		pointer.Scroll = inside ? ImGui::GetIO().MouseWheel : 0.0f;
		if (inside || m_Dragging)
		{
			session.SetViewportSize(static_cast<std::uint32_t>(pictureWidth),
									static_cast<std::uint32_t>(pictureHeight));
			session.ApplyViewportPointer(pointer);
		}
		if (!pointer.LeftDown && !pointer.RightDown && !pointer.MiddleDown)
			m_Dragging = false;

		session.SetViewportSize(static_cast<std::uint32_t>(pictureWidth), static_cast<std::uint32_t>(pictureHeight));
		std::string worldError;
		const RenderWorld world = session.BuildRenderWorld(worldError);
		const auto frameWidth = static_cast<std::uint32_t>(pictureWidth);
		const auto frameHeight = static_cast<std::uint32_t>(pictureHeight);
		std::vector<std::uint8_t> rendered;
		const bool submitted = m_Renderer != nullptr && m_Renderer(m_RendererUser, frameWidth, frameHeight, rendered);
		const std::size_t frameBytes = static_cast<std::size_t>(frameWidth) * frameHeight * 4;
		const bool vulkan = submitted && rendered.size() == frameBytes;
		int rasterWidth = pictureWidth;
		int rasterHeight = pictureHeight;
		if (!vulkan)
			RasterSize(pictureWidth, pictureHeight, rasterWidth, rasterHeight);
		m_Picture.resize(static_cast<std::size_t>(rasterWidth) * static_cast<std::size_t>(rasterHeight) * 4);
		m_PictureTexture.Rgba = m_Picture.data();
		m_PictureTexture.Width = static_cast<std::uint32_t>(rasterWidth);
		m_PictureTexture.Height = static_cast<std::uint32_t>(rasterHeight);
		const Bounds selection = session.SelectionBounds();
		m_RendererPicture = vulkan;
		ViewportPicture::Compose(session.GetViewport(), session.GetScene(), world, m_Picture.data(),
								 m_PictureTexture.Width, m_PictureTexture.Height, &selection,
								 vulkan ? rendered.data() : nullptr);
		if (session.IsPlaying())
			ImGui::TextUnformatted("Playing. Scripts and physics are running. Stop restores the edited scene.");
		ImGui::Image(ToTextureId(&m_PictureTexture),
					 ImVec2(static_cast<float>(pictureWidth), static_cast<float>(pictureHeight)));
		if (!session.IsPlaying() && ImGui::BeginDragDropTarget())
		{
			if (const std::optional<std::filesystem::path> path = AcceptAssetPayload())
				ApplyAsset(session, *path, true);
			ImGui::EndDragDropTarget();
		}
		if (!worldError.empty())
			ImGui::TextUnformatted(worldError.c_str());

		ImGui::End();
	}

	void EditorInterface::DrawInspector(EditorSession& session)
	{
		ImGui::Begin("Inspector", nullptr, PanelFlags());
		SyncFields(session);

		Scene& scene = session.GetScene();
		ImGui::BeginDisabled(session.IsPlaying());
		SectionLabel("Scene");
		Vector3 gravity = scene.GetGravity();
		DragVector("Gravity", gravity, [&session](Vector3 value) { session.SetGravity(value); });
		const SceneLighting& lighting = scene.GetLighting();
		ImGui::Text("Environment: %s", lighting.Environment.empty() ? "Neutral" : lighting.Environment.c_str());
		if (!lighting.Environment.empty() && ImGui::Button("Clear Environment"))
			session.SetEnvironment("");
		float exposure = lighting.Exposure;
		if (ImGui::DragFloat("Exposure", &exposure, 0.01f, 0.0f, 16.0f))
			session.SetExposure(exposure);

		const Entity entity = session.GetSelection();
		if (!scene.IsAlive(entity))
		{
			ImGui::TextUnformatted("No entity selected");
			ImGui::EndDisabled();
			ImGui::End();
			return;
		}

		SectionLabel("Object");
		if (EditedText("Name", m_Tag.Value, false))
			session.SetTag(m_Tag.Value);
		Note(m_Tag);

		const Entity parent = scene.GetParent(entity);
		const std::string parentLabel = parent.IsValid() ? scene.GetTag(parent) : "None";
		if (ImGui::BeginCombo("Parent", parentLabel.c_str()))
		{
			if (ImGui::Selectable("None", !parent.IsValid()))
				session.SetParent(entity, {});
			for (const Entity candidate : scene.GetEntities())
			{
				if (candidate == entity)
					continue;
				const std::string candidateLabel =
					scene.IsPrefab(candidate) ? scene.GetPrefabName(candidate) : scene.GetTag(candidate);
				if (ImGui::Selectable(candidateLabel.c_str(), candidate == parent))
					session.SetParent(entity, candidate);
			}
			ImGui::EndCombo();
		}
		if (!session.GetLastError().empty())
			ImGui::TextColored(ImVec4(1.0f, 0.45f, 0.35f, 1.0f), "%s", session.GetLastError().c_str());

		SectionLabel("Transform");
		DragVector("Translation", scene.GetTranslation(entity),
				   [&session](Vector3 value) { session.SetTranslation(value); });
		const Vector3 euler = scene.GetRotationEuler(entity);
		float degrees[3] = {glm::degrees(euler.x), glm::degrees(euler.y), glm::degrees(euler.z)};
		if (ImGui::DragFloat3("Rotation", degrees, 0.5f))
		{
			session.SetRotationEuler(
				Vector3(glm::radians(degrees[0]), glm::radians(degrees[1]), glm::radians(degrees[2])));
		}
		DragVector("Scale", scene.GetScale(entity), [&session](Vector3 value) { session.SetScale(value); });

		ImGui::Separator();
		if (CameraComponent* camera = scene.TryGetComponent<CameraComponent>(entity))
		{
			float fieldOfViewDegrees = glm::degrees(camera->FieldOfView);
			if (ImGui::DragFloat("Field of View", &fieldOfViewDegrees, 0.5f, 1.0f, 179.0f))
			{
				CameraComponent updated = *camera;
				updated.FieldOfView = glm::radians(fieldOfViewDegrees);
				session.SetCamera(updated);
			}
			float nearPlane = camera->NearPlane;
			float farPlane = camera->FarPlane;
			if (ImGui::DragFloat("Near", &nearPlane, 0.01f, 0.001f, 1000.0f))
			{
				CameraComponent updated = *camera;
				updated.NearPlane = nearPlane;
				session.SetCamera(updated);
			}
			if (ImGui::DragFloat("Far", &farPlane, 0.5f, 0.01f, 100000.0f))
			{
				CameraComponent updated = *camera;
				updated.FarPlane = farPlane;
				session.SetCamera(updated);
			}
			bool primary = camera->Primary;
			if (ImGui::Checkbox("Primary Camera", &primary))
			{
				CameraComponent updated = *camera;
				updated.Primary = primary;
				session.SetCamera(updated);
			}
		}
		else if (ImGui::Button("Add Camera"))
			session.SetCamera({});

		if (DirectionalLightComponent* light = scene.TryGetComponent<DirectionalLightComponent>(entity))
		{
			float color[3] = {light->Color.x, light->Color.y, light->Color.z};
			float intensity = light->Intensity;
			if (ImGui::ColorEdit3("Light Color", color))
			{
				DirectionalLightComponent updated = *light;
				updated.Color = Vector3(color[0], color[1], color[2]);
				session.SetLight(updated);
			}
			if (ImGui::DragFloat("Intensity", &intensity, 0.01f, 0.0f, 1000.0f))
			{
				DirectionalLightComponent updated = *light;
				updated.Intensity = intensity;
				session.SetLight(updated);
			}
		}
		else if (ImGui::Button("Add Light"))
			session.SetLight({});

		ImGui::Separator();
		if (PrimitiveComponent* primitive = scene.TryGetComponent<PrimitiveComponent>(entity))
		{
			const char* shapes[] = {"Cube", "Sphere", "Plane"};
			int shape = static_cast<int>(primitive->Shape);
			if (ImGui::Combo("Shape", &shape, shapes, 3))
			{
				PrimitiveComponent updated = *primitive;
				updated.Shape = static_cast<PrimitiveShape>(shape);
				session.SetPrimitive(updated);
			}
			DragVector("Size", primitive->Size,
					   [&session, primitive](Vector3 value)
					   {
						   PrimitiveComponent updated = *primitive;
						   updated.Size = value;
						   session.SetPrimitive(updated);
					   });
		}
		else if (ImGui::Button("Add Cube"))
		{
			PrimitiveComponent created;
			session.SetPrimitive(created);
		}

		ImGui::Separator();
		SectionLabel("Mesh");
		if (EditedText("Mesh", m_MeshPath.Value, false))
			session.SetMesh(m_MeshPath.Value);
		Note(m_MeshPath);
		if (scene.HasComponent<MeshComponent>(entity) && ImGui::Button("Remove Mesh"))
			session.RemoveMesh();

		SectionLabel("Material");
		MaterialComponent material;
		if (const MaterialComponent* existing = scene.TryGetComponent<MaterialComponent>(entity))
			material = *existing;
		float color[4] = {material.BaseColorFactor.x, material.BaseColorFactor.y, material.BaseColorFactor.z,
						  material.BaseColorFactor.w};
		float emissive[3] = {material.EmissiveFactor.x, material.EmissiveFactor.y, material.EmissiveFactor.z};
		bool materialChanged = ImGui::ColorEdit4("Base Color", color);
		materialChanged = ImGui::DragFloat("Metallic", &material.MetallicFactor, 0.01f, 0.0f, 1.0f) || materialChanged;
		materialChanged =
			ImGui::DragFloat("Roughness", &material.RoughnessFactor, 0.01f, 0.0f, 1.0f) || materialChanged;
		materialChanged = ImGui::DragFloat3("Emissive", emissive, 0.01f) || materialChanged;
		if (materialChanged)
		{
			material.BaseColorFactor = Vector4(color[0], color[1], color[2], color[3]);
			material.EmissiveFactor = Vector3(emissive[0], emissive[1], emissive[2]);
			session.SetMaterial(material);
		}
		if (scene.HasComponent<MaterialComponent>(entity) && ImGui::Button("Remove Material"))
			session.RemoveMaterial();

		SectionLabel("Physics");
		if (const RigidBodyComponent* rigid = scene.TryGetComponent<RigidBodyComponent>(entity))
		{
			const char* types[] = {"Static", "Kinematic", "Dynamic"};
			int type = static_cast<int>(rigid->Type);
			if (ImGui::Combo("Body Type", &type, types, 3))
				session.AddRigidBody(static_cast<BodyType>(type));
			float mass = rigid->Mass;
			if (ImGui::DragFloat("Mass", &mass, 0.01f, 0.0f, 100000.0f))
				session.SetMass(mass);
			float linear = rigid->LinearDamping;
			float angular = rigid->AngularDamping;
			if (ImGui::DragFloat("Linear Damping", &linear, 0.01f, 0.0f, 100.0f))
				session.SetDamping(linear, rigid->AngularDamping);
			if (ImGui::DragFloat("Angular Damping", &angular, 0.01f, 0.0f, 100.0f))
				session.SetDamping(rigid->LinearDamping, angular);
			bool gravityEnabled = rigid->GravityEnabled;
			if (ImGui::Checkbox("Gravity", &gravityEnabled))
				session.SetGravityEnabled(gravityEnabled);
			bool locked = rigid->RotationLocked;
			if (ImGui::Checkbox("Lock Rotation", &locked))
				session.SetRotationLocked(locked);
			DragVector("Linear Velocity", rigid->LinearVelocity,
					   [&session](Vector3 value) { session.SetLinearVelocity(value); });
			DragVector("Angular Velocity", rigid->AngularVelocity,
					   [&session](Vector3 value) { session.SetAngularVelocity(value); });
			if (ImGui::Button("Remove Rigid Body"))
				session.RemoveRigidBody();
		}
		else if (ImGui::Button("Add Rigid Body"))
			session.AddRigidBody(BodyType::Dynamic);

		SectionLabel("Colliders");
		if (BoxColliderComponent* box = scene.TryGetComponent<BoxColliderComponent>(entity))
		{
			DragVector("Box Half Extents", box->HalfExtents,
					   [&session, box](Vector3 value)
					   {
						   BoxColliderComponent updated = *box;
						   updated.HalfExtents = value;
						   session.SetBoxCollider(updated);
					   });
			DragVector("Box Offset", box->Offset,
					   [&session, box](Vector3 value)
					   {
						   BoxColliderComponent updated = *box;
						   updated.Offset = value;
						   session.SetBoxCollider(updated);
					   });
		}
		else if (ImGui::Button("Add Box Collider"))
			session.SetBoxCollider({});

		if (SphereColliderComponent* sphere = scene.TryGetComponent<SphereColliderComponent>(entity))
		{
			float radius = sphere->Radius;
			if (ImGui::DragFloat("Sphere Radius", &radius, 0.01f, 0.0f, 1000.0f))
			{
				SphereColliderComponent updated = *sphere;
				updated.Radius = radius;
				session.SetSphereCollider(updated);
			}
			DragVector("Sphere Offset", sphere->Offset,
					   [&session, sphere](Vector3 value)
					   {
						   SphereColliderComponent updated = *sphere;
						   updated.Offset = value;
						   session.SetSphereCollider(updated);
					   });
		}
		else if (ImGui::Button("Add Sphere Collider"))
			session.SetSphereCollider({});

		if (CapsuleColliderComponent* capsule = scene.TryGetComponent<CapsuleColliderComponent>(entity))
		{
			float radius = capsule->Radius;
			float height = capsule->Height;
			if (ImGui::DragFloat("Capsule Radius", &radius, 0.01f, 0.0f, 1000.0f))
			{
				CapsuleColliderComponent updated = *capsule;
				updated.Radius = radius;
				session.SetCapsuleCollider(updated);
			}
			if (ImGui::DragFloat("Capsule Height", &height, 0.01f, 0.0f, 1000.0f))
			{
				CapsuleColliderComponent updated = *capsule;
				updated.Height = height;
				session.SetCapsuleCollider(updated);
			}
			DragVector("Capsule Offset", capsule->Offset,
					   [&session, capsule](Vector3 value)
					   {
						   CapsuleColliderComponent updated = *capsule;
						   updated.Offset = value;
						   session.SetCapsuleCollider(updated);
					   });
		}
		else if (ImGui::Button("Add Capsule Collider"))
			session.SetCapsuleCollider({});

		const bool hasCollider = scene.HasComponent<BoxColliderComponent>(entity) ||
								 scene.HasComponent<SphereColliderComponent>(entity) ||
								 scene.HasComponent<CapsuleColliderComponent>(entity);
		if (hasCollider)
		{
			float friction = 0.5f;
			float restitution = 0.0f;
			bool trigger = false;
			if (const BoxColliderComponent* box = scene.TryGetComponent<BoxColliderComponent>(entity))
			{
				friction = box->Friction;
				restitution = box->Restitution;
				trigger = box->IsTrigger;
			}
			else if (const SphereColliderComponent* sphere = scene.TryGetComponent<SphereColliderComponent>(entity))
			{
				friction = sphere->Friction;
				restitution = sphere->Restitution;
				trigger = sphere->IsTrigger;
			}
			else if (const CapsuleColliderComponent* capsule = scene.TryGetComponent<CapsuleColliderComponent>(entity))
			{
				friction = capsule->Friction;
				restitution = capsule->Restitution;
				trigger = capsule->IsTrigger;
			}
			if (ImGui::DragFloat("Friction", &friction, 0.01f, 0.0f, 100.0f))
				session.SetFriction(friction);
			if (ImGui::DragFloat("Restitution", &restitution, 0.01f, 0.0f, 1.0f))
				session.SetRestitution(restitution);
			if (ImGui::Checkbox("Trigger", &trigger))
				session.SetTrigger(trigger);
			if (ImGui::Button("Remove Colliders"))
				session.RemoveColliders();
		}

		SectionLabel("Script");
		if (EditedText("Script Name", m_ScriptName.Value, false) && scene.HasComponent<ScriptComponent>(entity))
			session.SetScriptName(m_ScriptName.Value);
		Note(m_ScriptName);
		ImGui::TextUnformatted("Script");
		ImGui::InputTextMultiline("##ScriptSource", &m_Script.Value, ImVec2(-1.0f, 180.0f));
		Note(m_Script);
		if (ImGui::Button("Apply Script"))
		{
			if (m_Script.Value.empty())
				session.RemoveScript();
			else
				session.SetScript(m_Script.Value, m_ScriptName.Value);
		}
		ImGui::SameLine();
		if (scene.HasComponent<ScriptComponent>(entity) && ImGui::Button("Remove Script"))
			session.RemoveScript();

		SectionLabel("Sound");
		if (const SoundComponent* sound = scene.TryGetComponent<SoundComponent>(entity))
		{
			ImGui::Text("Sound: %s", sound->AssetPath.c_str());
			float volume = sound->Volume;
			if (ImGui::DragFloat("Sound Volume", &volume, 0.01f, 0.0f, 1.0f))
			{
				SoundComponent updated = *sound;
				updated.Volume = volume;
				session.SetSound(std::move(updated));
			}
			bool loop = sound->Loop;
			if (ImGui::Checkbox("Loop Sound", &loop))
			{
				SoundComponent updated = *sound;
				updated.Loop = loop;
				session.SetSound(std::move(updated));
			}
			bool playOnStart = sound->PlayOnStart;
			if (ImGui::Checkbox("Play On Start", &playOnStart))
			{
				SoundComponent updated = *sound;
				updated.PlayOnStart = playOnStart;
				session.SetSound(std::move(updated));
			}
			if (ImGui::Button("Remove Sound"))
				session.RemoveSound();
		}
		else
			ImGui::TextUnformatted("No sound. Assign a wav, mp3, ogg, or flac.");

		ImGui::EndDisabled();
		ImGui::End();
	}

	void EditorInterface::DrawStatus(EditorSession& session, std::string_view deviceStatus)
	{
		const ImGuiViewport* view = ImGui::GetMainViewport();
		const float status = StatusHeight();
		ImGui::SetNextWindowPos(ImVec2(view->Pos.x, view->Pos.y + view->Size.y - status));
		ImGui::SetNextWindowSize(ImVec2(view->Size.x, status));
		ImGui::Begin("Status", nullptr, PanelFlags() | ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoScrollbar);

		if (!session.IsPlaying())
		{
			if (ImGui::Button("Play"))
				session.EnterPlay();
			ImGui::SameLine();
			if (ImGui::Button("Save"))
				RequestSave(session);
		}
		else if (ImGui::Button("Stop"))
			session.StopPlay();
		ImGui::SameLine();
		ImGui::Text("Mode: %s", session.IsPlaying() ? "Playing" : "Editing");
		ImGui::SameLine();
		const std::string sceneName =
			session.GetScenePath().empty() ? "Untitled" : session.GetScenePath().filename().string();
		ImGui::Text("Scene: %s%s", sceneName.c_str(), session.IsDirty() ? " *" : "");
		ImGui::Text("View: %s", m_RendererPicture ? "Vulkan renderer" : "CPU picture");
		ImGui::SameLine();
		ImGui::Text("Device: %.*s", static_cast<int>(deviceStatus.size()), deviceStatus.data());
		if (!session.GetLastError().empty())
		{
			ImGui::SameLine();
			ImGui::TextColored(ImVec4(1.0f, 0.55f, 0.45f, 1.0f), "%s", session.GetLastError().c_str());
		}

		ImGui::End();
	}

	void EditorInterface::DrawPrompt(EditorSession& session)
	{
		if (m_Prompt == FilePrompt::None)
			return;

		const ImGuiViewport* view = ImGui::GetMainViewport();
		const char* title = "Scene";
		if (m_Prompt == FilePrompt::ConfirmNew)
			title = "New Scene";
		else if (m_Prompt == FilePrompt::OpenScene)
			title = "Open Scene";
		else if (m_Prompt == FilePrompt::SaveScene)
			title = "Save Scene";
		else if (m_Prompt == FilePrompt::ExportGame)
			title = "Export Runtime";
		else if (m_Prompt == FilePrompt::ImportMesh)
			title = "Import glTF";
		else if (m_Prompt == FilePrompt::ImportEnvironment)
			title = "Import HDR";
		else if (m_Prompt == FilePrompt::ImportSound)
			title = "Import Sound";

		ImGui::SetNextWindowPos(ImVec2(view->Pos.x + view->Size.x * 0.5f, view->Pos.y + view->Size.y * 0.5f),
								ImGuiCond_Always, ImVec2(0.5f, 0.5f));
		ImGui::SetNextWindowSize(ImVec2(560.0f, m_Prompt == FilePrompt::ConfirmNew ? 140.0f : 460.0f),
								 ImGuiCond_Always);
		ImGui::Begin(title, nullptr, ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoResize);

		if (m_Prompt == FilePrompt::ConfirmNew)
		{
			ImGui::TextUnformatted("Discard unsaved changes?");
			if (ImGui::Button("Discard"))
			{
				m_Prompt = FilePrompt::None;
				if (!session.NewScene())
					m_PromptError = session.GetLastError();
			}
			ImGui::SameLine();
			if (ImGui::Button("Cancel"))
				m_Prompt = FilePrompt::None;
			ImGui::End();
			return;
		}

		std::string directory = m_BrowserDirectory.string();
		if (ImGui::InputText("Directory", &directory, ImGuiInputTextFlags_EnterReturnsTrue))
			SetBrowser(directory);
		if (ImGui::Button("Up"))
			SetBrowser(m_BrowserDirectory.parent_path());

		ImGui::BeginChild("Entries", ImVec2(0.0f, 240.0f), ImGuiChildFlags_Border);
		for (const BrowserEntry& entry : m_BrowserEntries)
		{
			const std::string label = entry.Kind == AssetKind::Directory ? entry.Name + "/" : entry.Name;
			if (!ImGui::Selectable(label.c_str()))
				continue;

			const std::filesystem::path path = m_BrowserDirectory / entry.Name;
			if (entry.Kind == AssetKind::Directory)
				SetBrowser(path);
			else
				m_FileName = entry.Name;
		}
		ImGui::EndChild();

		if (m_Prompt != FilePrompt::ExportGame)
			ImGui::InputText("File", &m_FileName);
		else
			ImGui::InputText("Runtime", &m_RuntimePath);

		if (!m_PromptError.empty())
			ImGui::TextColored(ImVec4(1.0f, 0.45f, 0.35f, 1.0f), "%s", m_PromptError.c_str());

		if (m_Prompt == FilePrompt::OpenScene && ImGui::Button("Open"))
		{
			const std::filesystem::path path = m_BrowserDirectory / m_FileName;
			if (session.Load(path))
				m_Prompt = FilePrompt::None;
			else
				m_PromptError = session.GetLastError();
		}
		if (m_Prompt == FilePrompt::SaveScene && ImGui::Button("Save"))
		{
			std::filesystem::path path = m_BrowserDirectory / m_FileName;
			if (path.extension() != ".tscene")
				path += ".tscene";
			if (session.Save(path))
				m_Prompt = FilePrompt::None;
			else
				m_PromptError = session.GetLastError();
		}
		if (m_Prompt == FilePrompt::ExportGame && ImGui::Button("Export"))
		{
			if (session.ExportRuntime(m_BrowserDirectory, m_RuntimePath))
				m_Prompt = FilePrompt::None;
			else
				m_PromptError = session.GetLastError();
		}
		if (m_Prompt == FilePrompt::ImportMesh && ImGui::Button("Import"))
		{
			const std::filesystem::path path = m_BrowserDirectory / m_FileName;
			const std::string stored = session.ImportMesh(path);
			if (stored.empty())
				m_PromptError = session.GetLastError();
			else if (!session.PlaceMesh(stored))
				m_PromptError = session.GetLastError();
			else
			{
				m_Prompt = FilePrompt::None;
				RefreshAssets(session.GetAssetRoot());
				m_AssetMessage.clear();
			}
		}
		if (m_Prompt == FilePrompt::ImportEnvironment && ImGui::Button("Import"))
		{
			const std::filesystem::path path = m_BrowserDirectory / m_FileName;
			const std::string stored = session.ImportEnvironment(path);
			if (stored.empty())
				m_PromptError = session.GetLastError();
			else
			{
				m_Prompt = FilePrompt::None;
				RefreshAssets(session.GetAssetRoot());
				m_AssetMessage.clear();
			}
		}
		if (m_Prompt == FilePrompt::ImportSound && ImGui::Button("Import"))
		{
			const std::filesystem::path path = m_BrowserDirectory / m_FileName;
			const std::string stored = session.ImportSound(path);
			if (stored.empty())
				m_PromptError = session.GetLastError();
			else
			{
				m_Prompt = FilePrompt::None;
				RefreshAssets(session.GetAssetRoot());
				m_AssetMessage.clear();
			}
		}
		ImGui::SameLine();
		if (ImGui::Button("Cancel"))
			m_Prompt = FilePrompt::None;

		ImGui::End();
	}

	void EditorInterface::ApplyShortcuts(EditorSession& session)
	{
		const ImGuiIO& io = ImGui::GetIO();
		if (io.KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_S))
			RequestSave(session);
		if (io.KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_O) && !session.IsPlaying())
			OpenPrompt(FilePrompt::OpenScene, session);
		if (io.KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_N) && !session.IsPlaying())
			RequestNew(session);
		if (io.WantTextInput)
			return;

		if (io.KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_Z) && !session.IsPlaying())
			session.Undo();
		if (io.KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_Y) && !session.IsPlaying())
			session.Redo();
		if (io.KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_D) && !session.IsPlaying())
			session.DuplicateSelection();
		if (ImGui::IsKeyPressed(ImGuiKey_Delete))
			session.DestroySelection();
		if (ImGui::IsKeyPressed(ImGuiKey_F))
			session.FrameSelection();
		if (ImGui::IsKeyPressed(ImGuiKey_W))
			session.GetViewport().SetTool(ViewportTool::Translate);
		if (ImGui::IsKeyPressed(ImGuiKey_E))
			session.GetViewport().SetTool(ViewportTool::Rotate);
		if (ImGui::IsKeyPressed(ImGuiKey_R))
			session.GetViewport().SetTool(ViewportTool::Scale);
	}

	void EditorInterface::RefreshAssets(const std::filesystem::path& directory)
	{
		std::error_code error;
		m_AssetDirectory = directory.empty() ? std::filesystem::current_path(error) : directory;
		if (!std::filesystem::is_directory(m_AssetDirectory, error))
			m_AssetDirectory = std::filesystem::current_path(error);

		m_AssetEntries.clear();
		for (std::filesystem::directory_iterator entry(m_AssetDirectory, error), end; !error && entry != end;
			 entry.increment(error))
		{
			if (m_AssetEntries.size() >= 400)
				break;

			const std::string name = entry->path().filename().string();
			if (name.empty() || name[0] == '.')
				continue;

			BrowserEntry item;
			item.Name = name;
			item.Kind = KindFor(entry->path(), entry->is_directory(error));
			m_AssetEntries.push_back(std::move(item));
		}

		std::sort(m_AssetEntries.begin(), m_AssetEntries.end(),
				  [](const BrowserEntry& left, const BrowserEntry& right)
				  {
					  const bool leftDirectory = left.Kind == AssetKind::Directory;
					  const bool rightDirectory = right.Kind == AssetKind::Directory;
					  if (leftDirectory != rightDirectory)
						  return leftDirectory;
					  return left.Name < right.Name;
				  });
	}

	void EditorInterface::ApplyAsset(EditorSession& session, const std::filesystem::path& path, bool place)
	{
		const AssetKind kind = KindFor(path, false);
		if (kind == AssetKind::Scene)
		{
			OpenAsset(session, path);
			return;
		}

		if (kind == AssetKind::Mesh)
		{
			if (place)
			{
				if (!session.PlaceMesh(path))
					m_AssetMessage = session.GetLastError();
				else
					m_AssetMessage.clear();
				return;
			}

			if (!session.GetScene().IsAlive(session.GetSelection()))
			{
				m_AssetMessage = "Select an entity before assigning a mesh";
				return;
			}
			std::error_code error;
			std::filesystem::path relative = std::filesystem::relative(path, session.GetAssetRoot(), error);
			if (error)
				relative = path;
			if (!session.SetMesh(relative.generic_string()))
				m_AssetMessage = session.GetLastError();
			else
				m_AssetMessage.clear();
			return;
		}

		if (kind == AssetKind::Sound)
		{
			if (place)
			{
				if (!session.PlaceSound(path))
					m_AssetMessage = session.GetLastError();
				else
					m_AssetMessage.clear();
				return;
			}

			if (!session.GetScene().IsAlive(session.GetSelection()))
			{
				m_AssetMessage = "Select an entity before assigning a sound";
				return;
			}
			SoundComponent sound;
			std::error_code error;
			std::filesystem::path relative = std::filesystem::relative(path, session.GetAssetRoot(), error);
			if (error)
				relative = path;
			sound.AssetPath = relative.generic_string();
			if (!session.SetSound(std::move(sound)))
				m_AssetMessage = session.GetLastError();
			else
				m_AssetMessage.clear();
			return;
		}

		if (kind == AssetKind::Environment)
		{
			std::error_code error;
			std::filesystem::path relative = std::filesystem::relative(path, session.GetAssetRoot(), error);
			if (error)
				relative = path;
			if (!session.SetEnvironment(relative.generic_string()))
				m_AssetMessage = session.GetLastError();
			else
				m_AssetMessage.clear();
			return;
		}

		if (kind == AssetKind::Script)
		{
			if (place)
			{
				if (!session.PlaceScript(path))
					m_AssetMessage = session.GetLastError();
				else
					m_AssetMessage.clear();
				return;
			}

			if (!session.GetScene().IsAlive(session.GetSelection()))
			{
				m_AssetMessage = "Select an entity before assigning a script";
				return;
			}
			if (!session.SetScriptFile(path))
				m_AssetMessage = session.GetLastError();
			else
				m_AssetMessage.clear();
		}
	}

	void EditorInterface::OpenAsset(EditorSession& session, const std::filesystem::path& path)
	{
		const std::string extension = path.extension().string();
		if (extension == ".tscene")
		{
			if (session.IsPlaying())
			{
				m_AssetMessage = "Stop play before opening a scene";
				return;
			}
			if (session.IsDirty())
			{
				m_PendingOpen = path;
				m_AssetMessage = "This scene has unsaved changes";
				return;
			}
			if (!session.Load(path))
				m_AssetMessage = session.GetLastError();
			else
				m_AssetMessage.clear();
			return;
		}

		if (extension == ".gltf" || extension == ".glb")
		{
			if (!session.GetScene().IsAlive(session.GetSelection()))
			{
				m_AssetMessage = "Select an entity before assigning a mesh";
				return;
			}
			std::error_code error;
			std::filesystem::path relative = std::filesystem::relative(path, session.GetAssetRoot(), error);
			if (error)
				relative = path;
			if (!session.SetMesh(relative.generic_string()))
				m_AssetMessage = session.GetLastError();
			else
				m_AssetMessage.clear();
		}
	}

	void EditorInterface::DrawAssetBrowser(EditorSession& session)
	{
		if (m_AssetRoot != session.GetAssetRoot())
		{
			m_AssetRoot = session.GetAssetRoot();
			RefreshAssets(m_AssetRoot);
		}

		ImGui::Begin("Asset Browser", nullptr, PanelFlags());
		SectionLabel("Project");
		if (ImGui::Button("Refresh"))
			RefreshAssets(m_AssetRoot);
		ImGui::SameLine();
		if (!session.IsPlaying() && ImGui::Button("Import Mesh"))
			OpenPrompt(FilePrompt::ImportMesh, session);
		ImGui::SameLine();
		if (!session.IsPlaying() && ImGui::Button("Import HDRI"))
			OpenPrompt(FilePrompt::ImportEnvironment, session);
		ImGui::SameLine();
		if (!session.IsPlaying() && ImGui::Button("Import Sound"))
			OpenPrompt(FilePrompt::ImportSound, session);
		if (ImGui::Button("Up Folder"))
			RefreshAssets(m_AssetDirectory.parent_path());
		ImGui::SameLine();
		ImGui::SetNextItemWidth(220.0f);
		ImGui::InputTextWithHint("##AssetFilter", "Filter files", &m_AssetFilter);
		ImGui::Text("Folder: %s", m_AssetDirectory.string().c_str());
		ImGui::TextUnformatted("Place adds the file to the scene. Assign uses the selected object.");
		if (!m_AssetMessage.empty())
			ImGui::TextColored(ImVec4(1.0f, 0.45f, 0.35f, 1.0f), "%s", m_AssetMessage.c_str());
		if (!m_PendingOpen.empty() && ImGui::Button("Open Anyway"))
		{
			if (!session.Load(m_PendingOpen))
				m_AssetMessage = session.GetLastError();
			else
				m_AssetMessage.clear();
			m_PendingOpen.clear();
		}

		const BrowserEntry* chosen = nullptr;
		for (const BrowserEntry& entry : m_AssetEntries)
		{
			if (entry.Kind != AssetKind::Directory && entry.Name == m_AssetSelection)
				chosen = &entry;
		}
		const std::filesystem::path chosenPath =
			chosen != nullptr ? m_AssetDirectory / chosen->Name : std::filesystem::path{};
		const bool meshOrScript =
			chosen != nullptr &&
			(chosen->Kind == AssetKind::Mesh || chosen->Kind == AssetKind::Script || chosen->Kind == AssetKind::Sound);
		const bool assignable = meshOrScript || (chosen != nullptr && chosen->Kind == AssetKind::Environment);
		ImGui::BeginDisabled(session.IsPlaying() || !meshOrScript);
		if (ImGui::Button("Place"))
			ApplyAsset(session, chosenPath, true);
		ImGui::EndDisabled();
		ImGui::SameLine();
		ImGui::BeginDisabled(session.IsPlaying() || !assignable);
		if (ImGui::Button("Assign"))
			ApplyAsset(session, chosenPath, false);
		ImGui::EndDisabled();

		ImGui::BeginChild("AssetEntries", ImVec2(0.0f, 0.0f), ImGuiChildFlags_Border);
		for (const BrowserEntry& entry : m_AssetEntries)
		{
			if (entry.Kind != AssetKind::Directory && !NameMatches(entry.Name, m_AssetFilter))
				continue;

			std::string label = entry.Name;
			if (entry.Kind == AssetKind::Directory)
				label += "/";
			else if (entry.Kind == AssetKind::Scene)
				label += "  scene";
			else if (entry.Kind == AssetKind::Mesh)
				label += "  mesh";
			else if (entry.Kind == AssetKind::Script)
				label += "  script";
			else if (entry.Kind == AssetKind::Environment)
				label += "  environment";
			else if (entry.Kind == AssetKind::Sound)
				label += "  sound";

			const bool selected = entry.Kind != AssetKind::Directory && entry.Name == m_AssetSelection;
			const bool clicked = ImGui::Selectable(label.c_str(), selected, ImGuiSelectableFlags_AllowDoubleClick);
			const std::filesystem::path path = m_AssetDirectory / entry.Name;
			if (entry.Kind != AssetKind::Directory && !session.IsPlaying() && ImGui::BeginDragDropSource())
			{
				const std::string text = path.string();
				ImGui::SetDragDropPayload("TENSION_ASSET", text.c_str(), text.size() + 1);
				ImGui::TextUnformatted(label.c_str());
				ImGui::EndDragDropSource();
			}
			if (!clicked)
				continue;

			if (entry.Kind == AssetKind::Directory)
			{
				m_AssetFilter.clear();
				RefreshAssets(path);
				break;
			}

			m_AssetSelection = entry.Name;
			if (ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left))
			{
				if (entry.Kind == AssetKind::Scene)
					OpenAsset(session, path);
				else if (!session.IsPlaying())
					ApplyAsset(session, path, true);
			}
			else if (!session.IsPlaying() && (entry.Kind == AssetKind::Mesh || entry.Kind == AssetKind::Script ||
											  entry.Kind == AssetKind::Environment || entry.Kind == AssetKind::Sound))
			{
				if (!session.AssignAsset(path))
					m_AssetMessage = session.GetLastError();
				else
					m_AssetMessage.clear();
			}
		}
		ImGui::EndChild();
		ImGui::End();
	}

	void EditorInterface::DrawConsole()
	{
		ImGui::Begin("Console", nullptr, PanelFlags());
		SectionLabel("Messages");
		if (m_Console != nullptr && ImGui::Button("Clear"))
			m_Console->Clear();
		ImGui::BeginChild("ConsoleLines");
		if (m_Console != nullptr)
		{
			const bool follow = ImGui::GetScrollY() >= ImGui::GetScrollMaxY() - 4.0f;
			for (const std::string& line : m_Console->Lines())
				ImGui::TextUnformatted(line.c_str());
			if (follow)
				ImGui::SetScrollHereY(1.0f);
		}
		ImGui::EndChild();
		ImGui::End();
	}

	void EditorInterface::DrawDock(EditorSession& session)
	{
		const ImGuiViewport* viewport = ImGui::GetMainViewport();
		const float status = StatusHeight();
		const float toolbar = ToolbarHeight();
		ImGui::SetNextWindowPos(ImVec2(viewport->WorkPos.x, viewport->WorkPos.y + toolbar));
		ImGui::SetNextWindowSize(ImVec2(viewport->WorkSize.x, std::max(1.0f, viewport->WorkSize.y - status - toolbar)));
		ImGui::SetNextWindowViewport(viewport->ID);
		const ImGuiWindowFlags hostFlags = ImGuiWindowFlags_NoDocking | ImGuiWindowFlags_NoTitleBar |
										   ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoResize |
										   ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoBringToFrontOnFocus |
										   ImGuiWindowFlags_NoNavFocus | ImGuiWindowFlags_NoBackground;
		ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0.0f);
		ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));
		ImGui::Begin("EditorHost", nullptr, hostFlags);
		ImGui::PopStyleVar(2);

		const ImGuiID dockspace = ImGui::GetID("TensionDock");
		if (!m_DockBuilt)
		{
			ImGui::DockBuilderRemoveNode(dockspace);
			ImGui::DockBuilderAddNode(dockspace, ImGuiDockNodeFlags_DockSpace);
			ImGui::DockBuilderSetNodeSize(dockspace, ImGui::GetWindowSize());
			ImGuiID rest = dockspace;
			ImGuiID left = 0;
			ImGuiID right = 0;
			ImGuiID center = 0;
			ImGuiID bottom = 0;
			ImGuiID view = 0;
			ImGuiID assets = 0;
			ImGuiID console = 0;
			ImGui::DockBuilderSplitNode(rest, ImGuiDir_Left, 0.22f, &left, &rest);
			ImGui::DockBuilderSplitNode(rest, ImGuiDir_Right, 0.30f, &right, &center);
			ImGui::DockBuilderSplitNode(center, ImGuiDir_Down, 0.30f, &bottom, &view);
			ImGui::DockBuilderSplitNode(bottom, ImGuiDir_Left, 0.55f, &assets, &console);
			ImGui::DockBuilderDockWindow("Hierarchy", left);
			ImGui::DockBuilderDockWindow("Inspector", right);
			ImGui::DockBuilderDockWindow("Viewport", view);
			ImGui::DockBuilderDockWindow("Asset Browser", assets);
			ImGui::DockBuilderDockWindow("Console", console);
			ImGui::DockBuilderFinish(dockspace);
			m_DockBuilt = true;
		}

		ImGui::DockSpace(dockspace, ImVec2(0.0f, 0.0f), ImGuiDockNodeFlags_PassthruCentralNode);
		(void)session;
		ImGui::End();
	}

	void EditorInterface::Draw(EditorSession& session, std::string_view deviceStatus, EditorConsole* console,
							   ViewportRenderer renderer, void* rendererUser)
	{
		ImGui::SetCurrentContext(static_cast<ImGuiContext*>(m_Context));
		m_Console = console;
		m_Renderer = renderer;
		m_RendererUser = rendererUser;
		m_RendererPicture = false;
		if (ImGui::IsMouseClicked(ImGuiMouseButton_Left))
			session.BeginCoalesce();

		BeginFields();
		DrawMenus(session);
		DrawToolbar(session);
		DrawDock(session);
		DrawHierarchy(session);
		DrawViewport(session);
		DrawInspector(session);
		DrawAssetBrowser(session);
		DrawConsole();
		DrawStatus(session, deviceStatus);
		DrawPrompt(session);
		ApplyShortcuts(session);
		EndFields();

		if (ImGui::IsMouseReleased(ImGuiMouseButton_Left))
			session.EndCoalesce();
	}

	void EditorInterface::DrawFrame(EditorSession& session, Window& window, std::string_view deviceStatus,
									EditorConsole* console, ViewportRenderer renderer, void* rendererUser)
	{
		ImGui::SetCurrentContext(static_cast<ImGuiContext*>(m_Context));
		if (window.GetLogicalWidth() == 0 || window.GetLogicalHeight() == 0 || window.GetWidth() == 0 ||
			window.GetHeight() == 0)
			return;

		ImGuiIO& io = ImGui::GetIO();
		const float logicalWidth = static_cast<float>(window.GetLogicalWidth());
		const float logicalHeight = static_cast<float>(window.GetLogicalHeight());
		const float framebufferWidth = static_cast<float>(window.GetWidth());
		const float framebufferHeight = static_cast<float>(window.GetHeight());
		io.DisplaySize = ImVec2(logicalWidth, logicalHeight);
		io.DisplayFramebufferScale = ImVec2(framebufferWidth / logicalWidth, framebufferHeight / logicalHeight);

		const WindowCursor cursor = window.GetCursor();
		if (cursor.Inside)
			io.AddMousePosEvent(cursor.X, cursor.Y);
		else
			io.AddMousePosEvent(-100000.0f, -100000.0f);

		std::vector<WindowInputEvent> events;
		window.ConsumeInput(events);
		for (const WindowInputEvent& event : events)
		{
			switch (event.Kind)
			{
				case WindowInputEvent::Type::MouseButton:
					io.AddMouseButtonEvent(ToImGuiButton(event.Button), event.Down);
					break;
				case WindowInputEvent::Type::Key:
					io.AddKeyEvent(ToImGuiKey(event.Key), event.Down);
					break;
				case WindowInputEvent::Type::Text:
					io.AddInputCharacter(event.Character);
					break;
				case WindowInputEvent::Type::Scroll:
					io.AddMouseWheelEvent(event.ScrollX, event.ScrollY);
					break;
			}
		}

		io.AddKeyEvent(ImGuiMod_Ctrl,
					   window.IsKeyDown(WindowKey::LeftControl) || window.IsKeyDown(WindowKey::RightControl));
		io.AddKeyEvent(ImGuiMod_Shift,
					   window.IsKeyDown(WindowKey::LeftShift) || window.IsKeyDown(WindowKey::RightShift));
		io.AddKeyEvent(ImGuiMod_Alt, window.IsKeyDown(WindowKey::LeftAlt) || window.IsKeyDown(WindowKey::RightAlt));
		io.AddKeyEvent(ImGuiMod_Super,
					   window.IsKeyDown(WindowKey::LeftSuper) || window.IsKeyDown(WindowKey::RightSuper));

		std::string title = "Tension Editor - ";
		title += session.GetScenePath().empty() ? "Untitled" : session.GetScenePath().filename().string();
		if (session.IsDirty())
			title += " *";
		if (session.IsPlaying())
			title += " (Play)";
		window.SetTitle(title);

		ImGui::NewFrame();
		Draw(session, deviceStatus, console, renderer, rendererUser);
		ImGui::Render();

		const auto pixels = static_cast<std::size_t>(window.GetWidth()) * static_cast<std::size_t>(window.GetHeight());
		m_Frame.assign(pixels * 4, 255);
		for (std::size_t index = 0; index < pixels; ++index)
		{
			m_Frame[index * 4 + 0] = 24;
			m_Frame[index * 4 + 1] = 24;
			m_Frame[index * 4 + 2] = 26;
		}

		const GuiDrawList list = FromImGui(ImGui::GetDrawData());
		RasterizeGuiDrawList(list, m_Frame.data(), window.GetWidth(), window.GetHeight());
		if (!window.PresentPixels(m_Frame.data(), window.GetWidth(), window.GetHeight()) && !m_PresentFailed)
		{
			m_PresentFailed = true;
			TN_WARN("Editor window did not present the interface");
		}
	}

} // namespace Tension::Editor
