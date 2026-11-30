#include <doctest/doctest.h>

#include "Tension/Math/Math.h"

TEST_CASE("Identity transform leaves a point unchanged")
{
	const Tension::Mat4 identity(1.0f);
	const Tension::Vector4 point(1.0f, 2.0f, 3.0f, 1.0f);
	const Tension::Vector4 transformed = identity * point;

	CHECK(transformed.x == doctest::Approx(point.x));
	CHECK(transformed.y == doctest::Approx(point.y));
	CHECK(transformed.z == doctest::Approx(point.z));
	CHECK(transformed.w == doctest::Approx(point.w));
}

TEST_CASE("Rotations use radians")
{
	const Tension::Mat4 rotation =
		glm::rotate(Tension::Mat4(1.0f), glm::radians(90.0f), Tension::Vector3(0.0f, 0.0f, 1.0f));
	const Tension::Vector4 transformed = rotation * Tension::Vector4(1.0f, 0.0f, 0.0f, 1.0f);

	CHECK(transformed.x == doctest::Approx(0.0f).epsilon(0.0001));
	CHECK(transformed.y == doctest::Approx(1.0f).epsilon(0.0001));
	CHECK(transformed.z == doctest::Approx(0.0f).epsilon(0.0001));
}

TEST_CASE("Perspective clip space is right-handed and zero-to-one")
{
	constexpr float nearPlane = 1.0f;
	constexpr float farPlane = 100.0f;
	const Tension::Mat4 projection = glm::perspective(glm::radians(90.0f), 1.0f, nearPlane, farPlane);

	const float rightHandedZeroToOne = farPlane / (nearPlane - farPlane);
	CHECK(projection[2][2] == doctest::Approx(rightHandedZeroToOne));
	CHECK(projection[2][3] == doctest::Approx(-1.0f));
}
