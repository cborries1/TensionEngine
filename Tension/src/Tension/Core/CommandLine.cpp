#include "Tension/Core/CommandLine.h"

#include <algorithm>
#include <cctype>
#include <stdexcept>

namespace Tension
{

	CommandLine::CommandLine(int argc, char** argv)
	{
		if (argc <= 0 || argv == nullptr)
			return;

		m_Args.reserve(static_cast<std::size_t>(argc));
		for (int index = 0; index < argc; ++index)
		{
			if (argv[index] != nullptr)
				m_Args.emplace_back(argv[index]);
		}
	}

	bool CommandLine::HasFlag(std::string_view flag) const
	{
		return std::find(m_Args.begin(), m_Args.end(), flag) != m_Args.end();
	}

	std::optional<std::uint64_t> CommandLine::GetUInt64(std::string_view option) const
	{
		for (std::size_t index = 0; index + 1 < m_Args.size(); ++index)
		{
			if (m_Args[index] != option)
				continue;

			const std::string& value = m_Args[index + 1];
			if (value.empty())
				return std::nullopt;

			const bool digits = std::all_of(value.begin(), value.end(),
											[](unsigned char character) { return std::isdigit(character) != 0; });
			if (!digits)
				return std::nullopt;

			try
			{
				return std::stoull(value);
			}
			catch (const std::exception&)
			{
				return std::nullopt;
			}
		}

		return std::nullopt;
	}

	std::optional<std::string> CommandLine::GetString(std::string_view option) const
	{
		for (std::size_t index = 0; index + 1 < m_Args.size(); ++index)
		{
			if (m_Args[index] != option)
				continue;

			if (m_Args[index + 1].empty())
				return std::nullopt;

			return m_Args[index + 1];
		}

		return std::nullopt;
	}

} // namespace Tension
