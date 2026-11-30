#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace Tension
{

	class CommandLine
	{
	public:
		CommandLine(int argc, char** argv);

		bool HasFlag(std::string_view flag) const;
		std::optional<std::uint64_t> GetUInt64(std::string_view option) const;
		std::optional<std::string> GetString(std::string_view option) const;

	private:
		std::vector<std::string> m_Args;
	};

} // namespace Tension
