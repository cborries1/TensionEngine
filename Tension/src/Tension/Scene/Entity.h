#pragma once

#include <cstdint>

namespace Tension
{

	// Index 0 is never a live entity. Generation changes when the index is reused.
	struct Entity
	{
		std::uint32_t Index = 0;
		std::uint32_t Generation = 0;

		constexpr bool IsValid() const
		{
			return Index != 0;
		}

		constexpr explicit operator bool() const
		{
			return IsValid();
		}

		constexpr bool operator==(const Entity& other) const = default;
		constexpr bool operator!=(const Entity& other) const = default;
	};

	// Lua numbers hold this value exactly. The high half is the generation.
	constexpr std::uint64_t PackEntity(Entity entity)
	{
		return (static_cast<std::uint64_t>(entity.Generation) << 32) | entity.Index;
	}

	constexpr Entity UnpackEntity(std::uint64_t packed)
	{
		Entity entity;
		entity.Index = static_cast<std::uint32_t>(packed);
		entity.Generation = static_cast<std::uint32_t>(packed >> 32);
		return entity;
	}

} // namespace Tension
