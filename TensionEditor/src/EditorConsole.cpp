#include "EditorConsole.h"

#include <cstddef>

namespace Tension::Editor
{

	namespace
	{

		const char* LevelName(LogLevel level)
		{
			switch (level)
			{
				case LogLevel::Trace:
					return "trace";
				case LogLevel::Info:
					return "info";
				case LogLevel::Warn:
					return "warn";
				case LogLevel::Error:
					return "error";
			}

			return "info";
		}

	} // namespace

	void EditorConsole::Push(LogLevel level, std::string_view message)
	{
		m_Lines.push_back(std::string("[") + LevelName(level) + "] " + std::string(message));
		if (m_Lines.size() > MaxLines)
			m_Lines.erase(m_Lines.begin(), m_Lines.end() - static_cast<std::ptrdiff_t>(MaxLines));
	}

	void EditorConsole::Clear()
	{
		m_Lines.clear();
	}

} // namespace Tension::Editor
