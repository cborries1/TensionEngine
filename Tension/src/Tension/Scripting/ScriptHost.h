#pragma once

#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>

namespace Tension
{

	// One native call. Argument indexes are zero-based. Values pushed here are the Lua results.
	class ScriptCall
	{
	public:
		int GetArgumentCount() const
		{
			return m_ArgumentCount;
		}

		bool IsNumber(int index) const;
		bool IsString(int index) const;
		bool IsBoolean(int index) const;

		double GetNumber(int index) const;
		std::int64_t GetInteger(int index) const;
		bool GetBoolean(int index) const;
		std::string GetString(int index) const;
		// Any argument as text, the way print shows it: numbers, booleans, nil, and tables too.
		std::string ToText(int index) const;

		void PushNumber(double value);
		void PushInteger(std::int64_t value);
		void PushBoolean(bool value);
		void PushString(std::string_view value);
		void PushNil();

	private:
		friend class ScriptHost;
		friend struct NativeInvoker;

		void* m_Lua = nullptr;
		int m_ArgumentCount = 0;
		int m_ResultCount = 0;
	};

	using ScriptFunction = void (*)(ScriptCall& call, void* userData);

	struct ScriptBinding
	{
		std::string_view Name;
		ScriptFunction Function = nullptr;
		void* UserData = nullptr;
	};

	// Owns one Lua state on the calling thread. print writes to the engine log.
	// Callers register natives and load isolated chunks. This type does not know about entities.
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

		// Registers each binding as a function on the global Tension table.
		// A later binding with the same name replaces the function.
		bool BindNatives(std::span<const ScriptBinding> bindings);

		// Compiles a chunk in an environment that reads globals and keeps its own assignments.
		// name appears in error messages, for example "player.lua:12: attempt to index a nil value".
		std::optional<std::uint64_t> LoadScript(std::string_view source, std::string_view name = "script");
		void ReleaseScript(std::uint64_t script);

		bool HasFunction(std::uint64_t script, std::string_view name);
		void SetInteger(std::uint64_t script, std::string_view name, std::int64_t value);
		std::optional<double> GetNumber(std::uint64_t script, std::string_view name);

		// A missing function succeeds. A runtime error fails and stores the last error.
		bool Call(std::uint64_t script, std::string_view name);
		bool Call(std::uint64_t script, std::string_view name, double argument);

		const std::string& GetLastError() const;

	private:
		struct State;

		bool CallWithArgument(std::uint64_t script, std::string_view name, const double* argument);

		std::unique_ptr<State> m_State;
	};

} // namespace Tension
