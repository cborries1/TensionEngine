#pragma once

#include <memory>
#include <optional>
#include <string_view>

namespace Tension
{

	// Owns one Lua state on the calling thread.
	// Callers pass raw Lua source. This type does not bind engine objects.
	class ScriptHost
	{
	public:
		ScriptHost();
		~ScriptHost();

		ScriptHost(const ScriptHost&) = delete;
		ScriptHost& operator=(const ScriptHost&) = delete;
		ScriptHost(ScriptHost&&) = delete;
		ScriptHost& operator=(ScriptHost&&) = delete;

		// Evaluates a chunk that returns one number.
		// Returns nullopt when the chunk does not load, does not run, or does not return a number.
		std::optional<double> EvaluateNumber(std::string_view chunk);

	private:
		struct State;
		std::unique_ptr<State> m_State;
	};

} // namespace Tension
