#pragma once

#include "Tension/Core/Log.h"

#include <string>
#include <string_view>
#include <vector>

namespace Tension::Editor
{

	// Lines shown in the editor console. The log sink appends here on the editor thread.
	class EditorConsole
	{
	public:
		static constexpr std::size_t MaxLines = 400;

		void Push(LogLevel level, std::string_view message);
		void Clear();

		const std::vector<std::string>& Lines() const
		{
			return m_Lines;
		}

	private:
		std::vector<std::string> m_Lines;
	};

} // namespace Tension::Editor
