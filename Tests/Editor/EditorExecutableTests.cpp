#include <doctest/doctest.h>

#include "TensionTestPaths.h"

#include <cstdint>
#include <fstream>
#include <string>
#include <vector>

#if defined(_WIN32)

namespace
{

	// IMAGE_SUBSYSTEM_WINDOWS_GUI and IMAGE_SUBSYSTEM_WINDOWS_CUI from the PE optional header.
	constexpr std::uint16_t WindowsGuiSubsystem = 2;
	constexpr std::uint16_t WindowsConsoleSubsystem = 3;

	std::uint16_t ReadU16(const std::vector<unsigned char>& bytes, std::size_t offset)
	{
		return static_cast<std::uint16_t>(bytes[offset] | (bytes[offset + 1] << 8));
	}

	std::uint32_t ReadU32(const std::vector<unsigned char>& bytes, std::size_t offset)
	{
		return static_cast<std::uint32_t>(bytes[offset]) | (static_cast<std::uint32_t>(bytes[offset + 1]) << 8) |
			   (static_cast<std::uint32_t>(bytes[offset + 2]) << 16) |
			   (static_cast<std::uint32_t>(bytes[offset + 3]) << 24);
	}

	std::uint16_t WindowsSubsystem(const std::string& path)
	{
		std::ifstream file(path, std::ios::binary);
		REQUIRE(file);
		const std::vector<unsigned char> bytes(std::istreambuf_iterator<char>(file), {});
		REQUIRE(bytes.size() > 0x40);
		REQUIRE(bytes[0] == 'M');
		REQUIRE(bytes[1] == 'Z');

		const std::uint32_t peOffset = ReadU32(bytes, 0x3C);
		REQUIRE(static_cast<std::size_t>(peOffset) + 24 + 70 <= bytes.size());
		REQUIRE(bytes[peOffset] == 'P');
		REQUIRE(bytes[peOffset + 1] == 'E');
		return ReadU16(bytes, static_cast<std::size_t>(peOffset) + 24 + 68);
	}

} // namespace

TEST_CASE("TensionEditor is a windowed executable")
{
	CHECK(WindowsSubsystem(TENSION_EDITOR_EXECUTABLE) == WindowsGuiSubsystem);
}

TEST_CASE("An exported game opens without a console window")
{
	CHECK(WindowsSubsystem(TENSION_RUNTIME_EXECUTABLE) == WindowsGuiSubsystem);
}

#endif
