#pragma once

#include "Tension/Core/Log.h"

#include <cstddef>
#include <deque>
#include <string>
#include <string_view>

namespace Tension::Editor
{

	struct ConsoleEntry
	{
		LogLevel Level = LogLevel::Info;
		std::string Text;
		// Seconds since the console was created.
		double Time = 0.0;
		// How many times this exact message arrived in a row.
		int Count = 1;
	};

	// Messages shown in the editor console. The log sink appends here on the editor thread.
	// A message equal to the previous one increases its count instead of adding a line.
	class EditorConsole
	{
	public:
		static constexpr std::size_t MaxEntries = 2000;

		EditorConsole();

		void Push(LogLevel level, std::string_view message);
		void Clear();

		const std::deque<ConsoleEntry>& Entries() const
		{
			return m_Entries;
		}
		std::size_t Count(LogLevel level) const;
		// Changes every time an entry is added or counted, so a view knows to scroll.
		std::size_t Revision() const
		{
			return m_Revision;
		}

	private:
		std::deque<ConsoleEntry> m_Entries;
		std::size_t m_Counts[4] = {};
		std::size_t m_Revision = 0;
		double m_Start = 0.0;
	};

} // namespace Tension::Editor
