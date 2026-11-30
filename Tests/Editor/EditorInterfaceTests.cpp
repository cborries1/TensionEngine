#include <doctest/doctest.h>

#include "EditorInterface.h"
#include "EditorSession.h"
#include "GuiDrawList.h"
#include "ViewportPicture.h"

#include "Tension/Renderer/Mesh.h"
#include "Tension/Renderer/PbrMaterial.h"

#include <imgui.h>
#include <imgui_internal.h>

#include <cstdint>
#include <filesystem>
#include <fstream>
#include <vector>

namespace
{

	bool PixelIsClear(const std::uint8_t* pixel)
	{
		return pixel[0] == Tension::Editor::ViewportPicture::ClearR &&
			   pixel[1] == Tension::Editor::ViewportPicture::ClearG &&
			   pixel[2] == Tension::Editor::ViewportPicture::ClearB;
	}

	bool TextureContains(ImTextureID id, std::uint8_t red, std::uint8_t green, std::uint8_t blue)
	{
		if (id == 0)
			return false;

		const auto* texture = reinterpret_cast<const Tension::Editor::GuiTexture*>(static_cast<std::uintptr_t>(id));
		if (texture == nullptr || texture->Rgba == nullptr || texture->Width == 0 || texture->Height == 0)
			return false;

		const std::size_t count = static_cast<std::size_t>(texture->Width) * texture->Height;
		for (std::size_t index = 0; index < count; ++index)
		{
			const std::uint8_t* pixel = texture->Rgba + index * 4;
			if (pixel[0] == red && pixel[1] == green && pixel[2] == blue)
				return true;
		}
		return false;
	}

	bool DrawDataContains(std::uint8_t red, std::uint8_t green, std::uint8_t blue)
	{
		const ImDrawData* data = ImGui::GetDrawData();
		if (data == nullptr)
			return false;

		for (int listIndex = 0; listIndex < data->CmdListsCount; ++listIndex)
		{
			const ImDrawList* list = data->CmdLists[listIndex];
			for (const ImDrawCmd& command : list->CmdBuffer)
			{
				if (command.UserCallback != nullptr)
					continue;
				if (TextureContains(command.TextureId, red, green, blue))
					return true;
			}
		}
		return false;
	}

	std::filesystem::path WriteTriangle(const std::filesystem::path& directory)
	{
		std::filesystem::create_directories(directory);
		const float positions[] = {0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f};
		const std::uint16_t indices[] = {0, 1, 2};
		{
			std::ofstream bin(directory / "triangle.bin", std::ios::binary);
			bin.write(reinterpret_cast<const char*>(positions), sizeof(positions));
			bin.write(reinterpret_cast<const char*>(indices), sizeof(indices));
		}

		std::ofstream gltf(directory / "triangle.gltf");
		gltf << R"({
			"asset":{"version":"2.0"},
			"scenes":[{"nodes":[0]}],
			"nodes":[{"mesh":0}],
			"meshes":[{"name":"Triangle","primitives":[{"attributes":{"POSITION":0},"indices":1,"material":0}]}],
			"materials":[{"name":"Paint","pbrMetallicRoughness":{"baseColorFactor":[0.2,0.3,0.4,1],"metallicFactor":0.1,"roughnessFactor":0.9}}],
			"accessors":[
				{"bufferView":0,"componentType":5126,"count":3,"type":"VEC3"},
				{"bufferView":1,"componentType":5123,"count":3,"type":"SCALAR"}
			],
			"bufferViews":[
				{"buffer":0,"byteOffset":0,"byteLength":36},
				{"buffer":0,"byteOffset":36,"byteLength":6}
			],
			"buffers":[{"uri":"triangle.bin","byteLength":42}]
		})";
		return directory / "triangle.gltf";
	}

	struct RendererProbe
	{
		Tension::Editor::EditorSession* Session = nullptr;
		bool Called = false;
		bool HasMesh = false;
		float LightRed = -1.0f;
		float LightIntensity = -1.0f;
		std::uint32_t Width = 0;
		std::uint32_t Height = 0;
	};

	bool RenderViewportProbe(void* user, std::uint32_t width, std::uint32_t height, std::vector<std::uint8_t>& rgba)
	{
		auto* probe = static_cast<RendererProbe*>(user);
		probe->Called = true;
		probe->Width = width;
		probe->Height = height;
		std::string error;
		const Tension::RenderWorld world = probe->Session->BuildRenderWorld(error);
		probe->LightRed = world.Sun.Color.x;
		probe->LightIntensity = world.Sun.Intensity;
		probe->HasMesh = error.empty() && world.Instances.size() == 1 && world.Instances[0].Geometry != nullptr &&
						 !world.Instances[0].Geometry->Primitives.empty() &&
						 world.Instances[0].Geometry->Primitives[0].Indices.size() >= 3 && world.Width == width &&
						 world.Height == height;
		rgba.assign(static_cast<std::size_t>(width) * height * 4, 255);
		for (std::size_t index = 0; index < rgba.size(); index += 4)
		{
			rgba[index] = 210;
			rgba[index + 1] = 25;
			rgba[index + 2] = 140;
		}
		return true;
	}

	bool RefuseViewport(void* user, std::uint32_t width, std::uint32_t height, std::vector<std::uint8_t>& rgba)
	{
		(void)width;
		(void)height;
		(void)rgba;
		auto* called = static_cast<bool*>(user);
		*called = true;
		return false;
	}

} // namespace

TEST_CASE("Gui rasterizer covers a triangle and respects its scissor")
{
	Tension::Editor::GuiDrawList list;
	Tension::Editor::GuiVertex a;
	a.X = 0.0f;
	a.Y = 0.0f;
	a.R = 240;
	a.G = 10;
	a.B = 10;
	Tension::Editor::GuiVertex b = a;
	b.X = 12.0f;
	Tension::Editor::GuiVertex c = a;
	c.Y = 12.0f;
	list.Vertices = {a, b, c};
	list.Indices = {0, 1, 2};
	Tension::Editor::GuiCommand command;
	command.ClipMinX = 0.0f;
	command.ClipMinY = 0.0f;
	command.ClipMaxX = 4.0f;
	command.ClipMaxY = 4.0f;
	command.IndexCount = 3;
	list.Commands.push_back(command);

	std::vector<std::uint8_t> pixels(8 * 8 * 4, 0);
	Tension::Editor::RasterizeGuiDrawList(list, pixels.data(), 8, 8);
	const std::uint8_t* inside = pixels.data() + (2 * 8 + 2) * 4;
	const std::uint8_t* clipped = pixels.data() + (6 * 8 + 1) * 4;
	CHECK(inside[0] == 240);
	CHECK(inside[1] == 10);
	CHECK(clipped[0] == 0);
}

TEST_CASE("Viewport picture draws an entity in front of the camera")
{
	Tension::Editor::EditorSession session;
	const Tension::Entity entity = session.CreateEntity("Box");
	REQUIRE(entity);
	CHECK(session.SetTranslation(Tension::Vector3(0.0f)));
	session.SetViewportSize(80, 60);

	std::string error;
	const Tension::RenderWorld world = session.BuildRenderWorld(error);
	std::vector<std::uint8_t> pixels(80 * 60 * 4, 0);
	Tension::Editor::ViewportPicture::Draw(session.GetViewport(), session.GetScene(), world, pixels.data(), 80, 60);

	const std::uint8_t* center = pixels.data() + (30 * 80 + 40) * 4;
	CHECK_FALSE(PixelIsClear(center));
}

TEST_CASE("Viewport pointer selects and transforms the entity")
{
	Tension::Editor::EditorSession session;
	const Tension::Entity center = session.CreateEntity("Center");
	REQUIRE(center);
	CHECK(session.SetTranslation(Tension::Vector3(0.0f)));
	const Tension::Entity side = session.CreateEntity("Side");
	REQUIRE(side);
	CHECK(session.SetTranslation(Tension::Vector3(8.0f, 0.0f, 0.0f)));
	session.SetViewportSize(320, 240);

	Tension::Editor::ViewportPointer select;
	select.X = 160.0f;
	select.Y = 120.0f;
	select.LeftDown = true;
	select.LeftPressed = true;
	const Tension::Editor::ViewportAction selected = session.ApplyViewportPointer(select);
	CHECK(selected.SelectionChanged);
	CHECK(session.GetSelection() == center);

	const float length = session.GetViewport().GizmoLength(session.GetScene());
	float startX = 0.0f;
	float startY = 0.0f;
	float endX = 0.0f;
	float endY = 0.0f;
	const Tension::Vector3 axisPoint(length * 0.5f, 0.0f, 0.0f);
	const Tension::Vector3 draggedPoint(length * 0.5f + 2.0f, 0.0f, 0.0f);
	REQUIRE(session.GetViewport().GetCamera().WorldToScreen(axisPoint, 320.0f, 240.0f, startX, startY));
	REQUIRE(session.GetViewport().GetCamera().WorldToScreen(draggedPoint, 320.0f, 240.0f, endX, endY));

	Tension::Editor::ViewportPointer press;
	press.X = startX;
	press.Y = startY;
	press.LeftDown = true;
	press.LeftPressed = true;
	session.ApplyViewportPointer(press);
	Tension::Editor::ViewportPointer drag = press;
	drag.LeftPressed = false;
	drag.X = endX;
	drag.Y = endY;
	const Tension::Editor::ViewportAction translated = session.ApplyViewportPointer(drag);
	CHECK(translated.TransformChanged);
	const Tension::Vector3 moved = session.GetScene().GetTranslation(center);
	CHECK(moved.x == doctest::Approx(2.0f).epsilon(0.05));
	CHECK(moved.y == doctest::Approx(0.0f).epsilon(0.05));
	CHECK(moved.z == doctest::Approx(0.0f).epsilon(0.05));

	CHECK(session.SetTranslation(Tension::Vector3(0.0f)));
	session.GetViewport().SetTool(Tension::Editor::ViewportTool::Scale);
	session.ApplyViewportPointer(press);
	const Tension::Editor::ViewportAction scaled = session.ApplyViewportPointer(drag);
	CHECK(scaled.TransformChanged);
	CHECK(session.GetScene().GetScale(center).x > 1.5f);

	CHECK(session.SetScale(Tension::Vector3(1.0f)));
	session.GetViewport().SetTool(Tension::Editor::ViewportTool::Rotate);
	const Tension::Vector3 ringStart(length, 0.0f, 0.0f);
	const Tension::Vector3 ringEnd(0.0f, 0.0f, length);
	REQUIRE(session.GetViewport().GetCamera().WorldToScreen(ringStart, 320.0f, 240.0f, startX, startY));
	REQUIRE(session.GetViewport().GetCamera().WorldToScreen(ringEnd, 320.0f, 240.0f, endX, endY));
	press.X = startX;
	press.Y = startY;
	drag.X = endX;
	drag.Y = endY;
	session.ApplyViewportPointer(press);
	const Tension::Editor::ViewportAction rotated = session.ApplyViewportPointer(drag);
	CHECK(rotated.TransformChanged);
	const Tension::TransformComponent* transform =
		session.GetScene().TryGetComponent<Tension::TransformComponent>(center);
	REQUIRE(transform != nullptr);
	const Tension::Vector3 turned = transform->Rotation * Tension::Vector3(1.0f, 0.0f, 0.0f);
	CHECK(turned.z > 0.5f);

	session.ApplyViewportPointer({});
	const Tension::Vector3 beforeOrbit = session.GetViewport().GetCamera().Position();
	Tension::Editor::ViewportPointer orbit;
	orbit.X = 20.0f;
	orbit.Y = 20.0f;
	orbit.RightDown = true;
	orbit.RightPressed = true;
	session.ApplyViewportPointer(orbit);
	orbit.RightPressed = false;
	orbit.X = 90.0f;
	CHECK(session.ApplyViewportPointer(orbit).CameraMoved);
	CHECK(glm::length(session.GetViewport().GetCamera().Position() - beforeOrbit) > 0.05f);

	CHECK(session.EnterPlay());
	const Tension::Vector3 playing = session.GetScene().GetTranslation(center);
	session.GetViewport().SetTool(Tension::Editor::ViewportTool::Translate);
	press.X = startX;
	press.Y = startY;
	session.ApplyViewportPointer(press);
	drag.X = endX;
	drag.Y = endY;
	const Tension::Editor::ViewportAction blocked = session.ApplyViewportPointer(drag);
	CHECK_FALSE(blocked.TransformChanged);
	CHECK(session.GetScene().GetTranslation(center).x == doctest::Approx(playing.x).epsilon(1.0e-4));
	CHECK(session.StopPlay());
}

TEST_CASE("The viewport shades a mesh by its material and the directional light")
{
	Tension::Editor::EditorViewport viewport;
	viewport.SetSize(80, 60);
	Tension::Scene scene;

	Tension::Mesh mesh;
	Tension::MeshPrimitive primitive;
	Tension::MeshVertex a;
	a.Position = {-1.0f, -1.0f, 1.0f};
	Tension::MeshVertex b;
	b.Position = {1.0f, -1.0f, 1.0f};
	Tension::MeshVertex c;
	c.Position = {0.0f, 1.0f, 1.0f};
	primitive.Vertices = {a, b, c};
	primitive.Indices = {0, 2, 1};
	Tension::PbrMaterial material;
	material.BaseColorFactor = {1.0f, 1.0f, 1.0f, 1.0f};
	mesh.Materials.push_back(material);
	mesh.Primitives.push_back(primitive);

	Tension::RenderWorld world;
	Tension::RenderInstance instance;
	instance.Geometry = &mesh;
	instance.Transform = Tension::Mat4(1.0f);
	world.Instances.push_back(instance);
	world.SceneCamera = viewport.GetCamera();
	world.Sun.Direction = {0.0f, 0.0f, -1.0f};
	world.Sun.Color = {1.0f, 0.0f, 0.0f};
	world.Sun.Intensity = 1.0f;

	std::vector<std::uint8_t> redLit(80 * 60 * 4, 0);
	Tension::Editor::ViewportPicture::Draw(viewport, scene, world, redLit.data(), 80, 60);
	const std::uint8_t* redCenter = redLit.data() + (30 * 80 + 40) * 4;
	CHECK(redCenter[0] > redCenter[1] + 20);

	world.Sun.Color = {1.0f, 1.0f, 1.0f};
	std::vector<std::uint8_t> whiteLit(80 * 60 * 4, 0);
	Tension::Editor::ViewportPicture::Draw(viewport, scene, world, whiteLit.data(), 80, 60);
	const std::uint8_t* whiteCenter = whiteLit.data() + (30 * 80 + 40) * 4;
	CHECK(whiteCenter[1] > redCenter[1] + 20);

	mesh.Materials[0].BaseColorFactor = {0.0f, 0.0f, 0.0f, 1.0f};
	mesh.Materials[0].EmissiveFactor = {0.0f, 1.0f, 0.0f};
	world.Sun.Intensity = 0.0f;
	std::vector<std::uint8_t> emissive(80 * 60 * 4, 0);
	Tension::Editor::ViewportPicture::Draw(viewport, scene, world, emissive.data(), 80, 60);
	const std::uint8_t* emissiveCenter = emissive.data() + (30 * 80 + 40) * 4;
	CHECK(emissiveCenter[1] > emissiveCenter[0] + 20);
}

TEST_CASE("The editor window builds, saves, and plays a scene")
{
	Tension::Editor::EditorSession session;
	Tension::Editor::EditorInterface interface;
	ImGui::GetIO().DisplaySize = ImVec2(1440.0f, 900.0f);
	ImGui::NewFrame();
	interface.Draw(session, "CPU viewport");
	ImGui::Render();
	CHECK(ImGui::FindWindowByName("Hierarchy") != nullptr);
	CHECK(session.GetScene().GetEntityCount() == 0);

	REQUIRE(session.CreateShape(Tension::PrimitiveShape::Plane));
	CHECK(session.FrameSelection());
	REQUIRE(session.CreateShape(Tension::PrimitiveShape::Cube));
	CHECK(session.FrameSelection());
	CHECK(session.SetTranslation({0.0f, 3.0f, 0.0f}));
	CHECK(session.AddRigidBody(Tension::BodyType::Dynamic));

	const std::filesystem::path path = std::filesystem::temp_directory_path() / "tension-window-scene" / "drop.tscene";
	std::filesystem::create_directories(path.parent_path());
	CHECK(session.Save(path));
	CHECK_FALSE(session.IsDirty());
	CHECK(session.GetScenePath() == path);

	ImGui::NewFrame();
	interface.Draw(session, "CPU viewport");
	ImGui::Render();
	CHECK(ImGui::FindWindowByName("Inspector") != nullptr);
	CHECK(session.GetScene().FindEntity("Cube"));
	CHECK(session.GetScene().FindEntity("Plane"));

	CHECK(session.EnterPlay());
	const float start = session.GetScene().GetTranslation(session.GetScene().FindEntity("Cube")).y;
	bool played = true;
	for (int step = 0; step < 90; ++step)
		played = session.StepPlay(1.0f / 60.0f) && played;
	CHECK(played);
	CHECK(session.GetScene().GetTranslation(session.GetScene().FindEntity("Cube")).y < start);

	ImGui::NewFrame();
	interface.Draw(session, "CPU viewport");
	ImGui::Render();
	CHECK(ImGui::FindWindowByName("Status") != nullptr);

	CHECK(session.StopPlay());
	CHECK(session.GetScene().GetTranslation(session.GetScene().FindEntity("Cube")).y ==
		  doctest::Approx(3.0f).epsilon(1.0e-3));

	Tension::Editor::EditorSession loaded;
	CHECK(loaded.Load(path));
	const Tension::Entity cube = loaded.GetScene().FindEntity("Cube");
	REQUIRE(cube);
	CHECK(loaded.GetScene().GetTranslation(cube).y == doctest::Approx(3.0f));
	const Tension::RigidBodyComponent* body = loaded.GetScene().TryGetComponent<Tension::RigidBodyComponent>(cube);
	REQUIRE(body != nullptr);
	CHECK(body->Type == Tension::BodyType::Dynamic);
}

TEST_CASE("Viewport picture keeps a renderer image and falls back without one")
{
	Tension::Editor::EditorViewport viewport;
	viewport.SetSize(8, 8);
	Tension::Scene scene;
	Tension::Mesh mesh;
	Tension::MeshPrimitive primitive;
	primitive.Indices = {0, 1, 2};
	mesh.Primitives.push_back(std::move(primitive));
	Tension::RenderWorld world;
	Tension::RenderInstance instance;
	instance.Geometry = &mesh;
	instance.Transform = Tension::Mat4(1.0f);
	world.Instances.push_back(instance);

	std::vector<std::uint8_t> rendered(8 * 8 * 4, 255);
	for (std::size_t index = 0; index < rendered.size(); index += 4)
	{
		rendered[index] = 210;
		rendered[index + 1] = 25;
		rendered[index + 2] = 140;
	}
	std::vector<std::uint8_t> pixels(rendered.size(), 0);
	Tension::Editor::ViewportPicture::Compose(viewport, scene, world, pixels.data(), 8, 8, nullptr, rendered.data());
	CHECK(pixels[0] == 210);
	CHECK(pixels[1] == 25);
	CHECK(pixels[2] == 140);

	Tension::Editor::ViewportPicture::Compose(viewport, scene, world, pixels.data(), 8, 8, nullptr, nullptr);
	CHECK(PixelIsClear(pixels.data()));
}

TEST_CASE("Editor viewport shows the renderer image for an imported mesh and light")
{
	const std::filesystem::path directory = std::filesystem::temp_directory_path() / "tension-editor-vulkan-viewport";
	std::filesystem::remove_all(directory);
	WriteTriangle(directory);

	Tension::Editor::EditorSession session;
	session.SetAssetRoot(directory);
	const Tension::Entity light = session.CreateLight();
	REQUIRE(light);
	Tension::DirectionalLightComponent red;
	red.Color = {1.0f, 0.0f, 0.0f};
	red.Intensity = 4.0f;
	CHECK(session.SetLight(red));
	const Tension::Entity mesh = session.PlaceMesh("triangle.gltf");
	REQUIRE(mesh);

	RendererProbe probe;
	probe.Session = &session;
	Tension::Editor::EditorInterface interface;
	ImGui::GetIO().DisplaySize = ImVec2(1440.0f, 900.0f);
	ImGui::NewFrame();
	interface.Draw(session, "Vulkan device acquired");
	ImGui::Render();

	ImGui::NewFrame();
	interface.Draw(session, "Vulkan device acquired", nullptr, RenderViewportProbe, &probe);
	ImGui::Render();

	CHECK(probe.Called);
	CHECK(probe.Width > 32);
	CHECK(probe.Height > 32);
	CHECK(probe.HasMesh);
	CHECK(probe.LightRed == doctest::Approx(1.0f));
	CHECK(probe.LightIntensity == doctest::Approx(4.0f));
	CHECK(DrawDataContains(210, 25, 140));

	bool refused = false;
	ImGui::NewFrame();
	interface.Draw(session, "Vulkan frame failed", nullptr, RefuseViewport, &refused);
	ImGui::Render();
	CHECK(refused);
	CHECK_FALSE(DrawDataContains(210, 25, 140));
	CHECK(DrawDataContains(Tension::Editor::ViewportPicture::ClearR, Tension::Editor::ViewportPicture::ClearG,
						   Tension::Editor::ViewportPicture::ClearB));
}

TEST_CASE("Editor interface builds the hierarchy, viewport, and inspector")
{
	Tension::Editor::EditorSession session;
	REQUIRE(session.CreateEntity("Crate"));
	CHECK(session.IsDirty());
	CHECK(session.NewScene());
	CHECK_FALSE(session.IsDirty());
	CHECK(session.GetScene().GetEntityCount() == 0);
	REQUIRE(session.CreateEntity("Crate"));

	Tension::Editor::EditorInterface interface;
	ImGui::GetIO().DisplaySize = ImVec2(1440.0f, 900.0f);
	ImGui::NewFrame();
	interface.Draw(session, "No Vulkan physical device is available");
	ImGui::Render();

	const ImDrawData* data = ImGui::GetDrawData();
	REQUIRE(data != nullptr);
	CHECK(data->TotalVtxCount > 0);
	CHECK(ImGui::FindWindowByName("Toolbar") != nullptr);
	CHECK(ImGui::FindWindowByName("Hierarchy") != nullptr);
	CHECK(ImGui::FindWindowByName("Viewport") != nullptr);
	CHECK(ImGui::FindWindowByName("Inspector") != nullptr);
	CHECK(ImGui::FindWindowByName("Asset Browser") != nullptr);
	CHECK(ImGui::FindWindowByName("Console") != nullptr);
	CHECK(ImGui::FindWindowByName("Status") != nullptr);
}

TEST_CASE("Editor session save records the scene path and clears the dirty flag")
{
	Tension::Editor::EditorSession session;
	REQUIRE(session.CreateEntity("Crate"));
	CHECK(session.IsDirty());
	const std::filesystem::path path =
		std::filesystem::temp_directory_path() / "tension-editor-interface" / "game.tscene";
	std::filesystem::create_directories(path.parent_path());
	CHECK(session.Save(path));
	CHECK_FALSE(session.IsDirty());
	CHECK(session.GetScenePath() == path);

	Tension::Editor::EditorSession loaded;
	CHECK(loaded.Load(path));
	CHECK(loaded.GetScenePath() == path);
	CHECK(loaded.GetScene().FindEntity("Crate"));
}

TEST_CASE("Viewport picture draws a heavy mesh as its bounds")
{
	Tension::Editor::EditorViewport viewport;
	viewport.SetSize(80, 60);
	Tension::Scene scene;
	const Tension::Entity entity = scene.CreateEntity("Heavy");
	Tension::MeshComponent component;
	component.AssetPath = "heavy.gltf";
	scene.AddComponent(entity, component);
	viewport.Select(entity);

	Tension::Mesh mesh;
	Tension::MeshPrimitive primitive;
	const float signs[2] = {-0.6f, 0.6f};
	for (const float x : signs)
	{
		for (const float y : signs)
		{
			for (const float z : signs)
			{
				Tension::MeshVertex vertex;
				vertex.Position = {x, y, z};
				primitive.Vertices.push_back(vertex);
			}
		}
	}
	primitive.Indices.assign((Tension::Editor::ViewportPicture::TriangleBudget + 1) * 3, 0);
	Tension::PbrMaterial material;
	material.BaseColorFactor = {0.2f, 0.8f, 0.3f, 1.0f};
	mesh.Materials.push_back(material);
	mesh.Primitives.push_back(std::move(primitive));

	Tension::RenderWorld world;
	Tension::RenderInstance instance;
	instance.Geometry = &mesh;
	instance.Transform = Tension::Mat4(1.0f);
	world.Instances.push_back(instance);
	world.Sun.Direction = {-0.2f, -1.0f, -0.1f};

	std::vector<std::uint8_t> pixels(80 * 60 * 4, 0);
	Tension::Editor::ViewportPicture::Draw(viewport, scene, world, pixels.data(), 80, 60);
	const std::uint8_t* center = pixels.data() + (30 * 80 + 40) * 4;
	CHECK_FALSE(PixelIsClear(center));
}

TEST_CASE("Rotate and scale gizmos move descendants")
{
	Tension::Editor::EditorSession session;
	const Tension::Entity root = session.CreateEntity("Root");
	REQUIRE(root);
	CHECK(session.SetTranslation(Tension::Vector3(0.0f)));
	const Tension::Entity child = session.CreateEntity("Child");
	REQUIRE(child);
	CHECK(session.SetTranslation(Tension::Vector3(2.0f, 0.0f, 0.0f)));
	CHECK(session.Select(root));
	CHECK(session.SetParent(child, root));
	session.SetViewportSize(320, 240);

	const float length = session.GetViewport().GizmoLength(session.GetScene());
	float startX = 0.0f;
	float startY = 0.0f;
	float endX = 0.0f;
	float endY = 0.0f;
	REQUIRE(session.GetViewport().GetCamera().WorldToScreen(Tension::Vector3(length, 0.0f, 0.0f), 320.0f, 240.0f,
															startX, startY));
	REQUIRE(session.GetViewport().GetCamera().WorldToScreen(Tension::Vector3(0.0f, 0.0f, length), 320.0f, 240.0f, endX,
															endY));

	session.GetViewport().SetTool(Tension::Editor::ViewportTool::Rotate);
	Tension::Editor::ViewportPointer press;
	press.X = startX;
	press.Y = startY;
	press.LeftDown = true;
	press.LeftPressed = true;
	session.ApplyViewportPointer(press);
	Tension::Editor::ViewportPointer drag = press;
	drag.LeftPressed = false;
	drag.X = endX;
	drag.Y = endY;
	CHECK(session.ApplyViewportPointer(drag).TransformChanged);
	const Tension::TransformComponent* transform =
		session.GetScene().TryGetComponent<Tension::TransformComponent>(root);
	REQUIRE(transform != nullptr);
	const Tension::Vector3 expected = transform->Rotation * Tension::Vector3(2.0f, 0.0f, 0.0f);
	const Tension::Vector3 moved = session.GetScene().GetTranslation(child);
	CHECK(glm::length(moved - expected) < 0.2f);
	CHECK(glm::length(moved - Tension::Vector3(2.0f, 0.0f, 0.0f)) > 0.2f);

	session.ApplyViewportPointer({});
	CHECK(session.Undo());
	CHECK(session.GetScene().GetTranslation(session.GetScene().FindEntity("Child")).x ==
		  doctest::Approx(2.0f).epsilon(1.0e-3));
}
