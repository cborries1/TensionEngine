#include <doctest/doctest.h>

#include "Tension/Core/Input.h"

#include <ostream>
#include <string>

TEST_CASE("Input tracks held keys and one-frame edges")
{
	Tension::InputState input;
	CHECK_FALSE(input.IsKeyDown(Tension::Key::Space));

	input.SetKey(Tension::Key::Space, true);
	CHECK(input.IsKeyDown(Tension::Key::Space));
	CHECK(input.WasKeyPressed(Tension::Key::Space));
	CHECK_FALSE(input.WasKeyReleased(Tension::Key::Space));

	// A repeated press while held is not a new edge.
	input.BeginFrame();
	input.SetKey(Tension::Key::Space, true);
	CHECK(input.IsKeyDown(Tension::Key::Space));
	CHECK_FALSE(input.WasKeyPressed(Tension::Key::Space));

	input.BeginFrame();
	input.SetKey(Tension::Key::Space, false);
	CHECK_FALSE(input.IsKeyDown(Tension::Key::Space));
	CHECK(input.WasKeyReleased(Tension::Key::Space));

	input.BeginFrame();
	CHECK_FALSE(input.WasKeyReleased(Tension::Key::Space));

	// Unknown keys are ignored.
	input.SetKey(Tension::Key::Unknown, true);
	CHECK_FALSE(input.IsKeyDown(Tension::Key::Unknown));
}

TEST_CASE("Input tracks mouse buttons, movement, and scroll")
{
	Tension::InputState input;
	input.SetMousePosition({100.0f, 50.0f});
	CHECK(input.GetMouseDelta().x == doctest::Approx(0.0f));
	input.SetMousePosition({110.0f, 45.0f});
	CHECK(input.GetMouseDelta().x == doctest::Approx(10.0f));
	CHECK(input.GetMouseDelta().y == doctest::Approx(-5.0f));
	input.AddScroll(1.5f);
	input.SetMouseButton(Tension::MouseButton::Right, true);
	CHECK(input.IsMouseDown(Tension::MouseButton::Right));
	CHECK(input.WasMousePressed(Tension::MouseButton::Right));
	CHECK(input.GetScroll() == doctest::Approx(1.5f));

	input.OffsetMouse({-100.0f, -40.0f});
	CHECK(input.GetMousePosition().x == doctest::Approx(10.0f));
	CHECK(input.GetMousePosition().y == doctest::Approx(5.0f));
	CHECK(input.GetMouseDelta().x == doctest::Approx(10.0f));

	input.BeginFrame();
	CHECK(input.GetMouseDelta().x == doctest::Approx(0.0f));
	CHECK(input.GetScroll() == doctest::Approx(0.0f));
	CHECK(input.IsMouseDown(Tension::MouseButton::Right));
	CHECK_FALSE(input.WasMousePressed(Tension::MouseButton::Right));
}

TEST_CASE("Losing focus releases everything that was held")
{
	Tension::InputState input;
	input.SetKey(Tension::Key::W, true);
	input.SetMouseButton(Tension::MouseButton::Left, true);
	input.BeginFrame();
	input.ReleaseAll();
	CHECK_FALSE(input.IsKeyDown(Tension::Key::W));
	CHECK(input.WasKeyReleased(Tension::Key::W));
	CHECK_FALSE(input.IsMouseDown(Tension::MouseButton::Left));
	CHECK(input.WasMouseReleased(Tension::MouseButton::Left));
}

TEST_CASE("Key and button names match case-insensitively")
{
	CHECK(Tension::InputState::KeyFromName("a") == Tension::Key::A);
	CHECK(Tension::InputState::KeyFromName("SPACE") == Tension::Key::Space);
	CHECK(Tension::InputState::KeyFromName("7") == Tension::Key::Digit7);
	CHECK(Tension::InputState::KeyFromName("F12") == Tension::Key::F12);
	CHECK(Tension::InputState::KeyFromName("LeftShift") == Tension::Key::LeftShift);
	CHECK(Tension::InputState::KeyFromName("return") == Tension::Key::Enter);
	CHECK(Tension::InputState::KeyFromName("Esc") == Tension::Key::Escape);
	CHECK(Tension::InputState::KeyFromName("UpArrow") == Tension::Key::Up);
	CHECK_FALSE(Tension::InputState::KeyFromName("NotAKey").has_value());
	CHECK_FALSE(Tension::InputState::KeyFromName("").has_value());
	CHECK(std::string(Tension::InputState::KeyName(Tension::Key::Keypad5)) == "Keypad5");

	for (std::size_t index = 1; index < Tension::InputState::KeyCount; ++index)
	{
		const auto key = static_cast<Tension::Key>(index);
		INFO(std::string(Tension::InputState::KeyName(key)));
		CHECK(Tension::InputState::KeyFromName(Tension::InputState::KeyName(key)) == key);
	}

	CHECK(Tension::InputState::MouseButtonFromName("left") == Tension::MouseButton::Left);
	CHECK(Tension::InputState::MouseButtonFromName("Middle") == Tension::MouseButton::Middle);
	CHECK_FALSE(Tension::InputState::MouseButtonFromName("Back").has_value());
}
