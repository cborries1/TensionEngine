#include "EditorConsole.h"

#include <chrono>

namespace Tension::Editor
{

	namespace
	{

		double NowSeconds()
		{
			using Clock = std::chrono::steady_clock;
			return std::chrono::duration<double>(Clock::now().time_since_epoch()).count();
		}

		std::size_t LevelIndex(LogLevel level)
		{
			const auto index = static_cast<std::size_t>(level);
			return index < 4 ? index : 1;
		}

	} // namespace

	EditorConsole::EditorConsole() : m_Start(NowSeconds()) {}

	void EditorConsole::Push(LogLevel level, std::string_view message)
	{
		++m_Revision;
		++m_Counts[LevelIndex(level)];
		if (!m_Entries.empty() && m_Entries.back().Level == level && m_Entries.back().Text == message)
		{
			++m_Entries.back().Count;
			m_Entries.back().Time = NowSeconds() - m_Start;
			return;
		}

		ConsoleEntry entry;
		entry.Level = level;
		entry.Text.assign(message.begin(), message.end());
		entry.Time = NowSeconds() - m_Start;
		m_Entries.push_back(std::move(entry));
		while (m_Entries.size() > MaxEntries)
			m_Entries.pop_front();
	}

	void EditorConsole::Clear()
	{
		m_Entries.clear();
		for (std::size_t& count : m_Counts)
			count = 0;
		++m_Revision;
	}

	std::size_t EditorConsole::Count(LogLevel level) const
	{
		return m_Counts[LevelIndex(level)];
	}

} // namespace Tension::Editor
