#include <doctest/doctest.h>

#include "Tension/Renderer/Camera.h"

TEST_CASE("Camera projects its target to the center and unprojects that pixel")
{
	Tension::Camera camera;
	camera.SetPerspective(Tension::Pi * 0.5f, 2.0f, 0.1f, 100.0f);
	camera.LookAt(Tension::Vector3(0.0f, 0.0f, 5.0f), Tension::Vector3(0.0f), Tension::Vector3(0.0f, 1.0f, 0.0f));

	float pixelX = 0.0f;
	float pixelY = 0.0f;
	REQUIRE(camera.WorldToScreen(Tension::Vector3(0.0f), 200.0f, 100.0f, pixelX, pixelY));
	CHECK(pixelX == doctest::Approx(100.0f).epsilon(1.0e-3));
	CHECK(pixelY == doctest::Approx(50.0f).epsilon(1.0e-3));

	Tension::Vector3 origin;
	Tension::Vector3 direction;
	REQUIRE(camera.ScreenPointToRay(pixelX, pixelY, 200.0f, 100.0f, origin, direction));
	const Tension::Vector3 towardTarget = Tension::Vector3(0.0f) - camera.Position();
	const float alignment = glm::dot(direction, towardTarget) / (glm::length(direction) * glm::length(towardTarget));
	CHECK(alignment == doctest::Approx(1.0f).epsilon(1.0e-4));

	Tension::Vector3 rightOrigin;
	Tension::Vector3 rightDirection;
	REQUIRE(camera.ScreenPointToRay(180.0f, 50.0f, 200.0f, 100.0f, rightOrigin, rightDirection));
	const Tension::Vector3 cameraRight = glm::normalize(glm::cross(towardTarget, Tension::Vector3(0.0f, 1.0f, 0.0f)));
	CHECK(glm::dot(rightDirection, cameraRight) > 0.1f);
}
