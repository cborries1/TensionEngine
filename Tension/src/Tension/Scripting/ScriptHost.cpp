#include "Tension/Scripting/ScriptHost.h"

#include "Tension/Core/Assert.h"
#include "Tension/Core/Log.h"

#include <limits>
#include <string>
#include <unordered_map>
#include <utility>

// Lua 5.5 declares LUA_API as extern without C linkage. The library is compiled
// as C, so the declarations have to be pulled in as C linkage.
extern "C"
{
#include <lua.h>
#include <lauxlib.h>
#include <lualib.h>
}

namespace Tension
{

	namespace
	{

		// print writes to the engine log, which the editor console and log file show.
		int LogPrint(lua_State* lua)
		{
			const int count = lua_gettop(lua);
			std::string line;
			for (int index = 1; index <= count; ++index)
			{
				std::size_t length = 0;
				const char* text = luaL_tolstring(lua, index, &length);
				if (index > 1)
					line += '	';
				line.append(text, length);
				lua_pop(lua, 1);
			}
			TN_INFO("{}", line);
			return 0;
		}

		// Message handler for script calls. Adds the Lua stack to the error.
		int Traceback(lua_State* lua)
		{
			const char* message = lua_tostring(lua, 1);
			if (message == nullptr)
				message = luaL_tolstring(lua, 1, nullptr);
			luaL_traceback(lua, lua, message, 1);
			return 1;
		}

		struct NativeBinding
		{
			ScriptFunction Function = nullptr;
			void* UserData = nullptr;
		};

	} // namespace

	struct NativeInvoker
	{
		static int Thunk(lua_State* lua)
		{
			auto* binding = static_cast<NativeBinding*>(lua_touserdata(lua, lua_upvalueindex(1)));
			ScriptCall call;
			call.m_Lua = lua;
			call.m_ArgumentCount = lua_gettop(lua);
			if (binding != nullptr && binding->Function != nullptr)
				binding->Function(call, binding->UserData);
			return call.m_ResultCount;
		}
	};

	namespace
	{

		class StackScope
		{
		public:
			explicit StackScope(lua_State* lua) : m_Lua(lua), m_Top(lua_gettop(lua)) {}

			~StackScope()
			{
				lua_settop(m_Lua, m_Top);
			}

			StackScope(const StackScope&) = delete;
			StackScope& operator=(const StackScope&) = delete;

		private:
			lua_State* m_Lua = nullptr;
			int m_Top = 0;
		};

		bool PushEnvironment(lua_State* lua, std::uint64_t script)
		{
			if (script == 0 || script > static_cast<std::uint64_t>(std::numeric_limits<int>::max()))
				return false;

			lua_rawgeti(lua, LUA_REGISTRYINDEX, static_cast<int>(script));
			if (!lua_istable(lua, -1))
			{
				lua_pop(lua, 1);
				return false;
			}

			return true;
		}

		const char* LuaString(lua_State* lua, int index)
		{
			const char* message = lua_tostring(lua, index);
			return message != nullptr ? message : "Script failed";
		}

	} // namespace

	struct ScriptHost::State
	{
		lua_State* Lua = nullptr;
		std::string LastError;
		std::unordered_map<std::string, std::unique_ptr<NativeBinding>> Natives;
	};

	bool ScriptCall::IsNumber(int index) const
	{
		if (m_Lua == nullptr || index < 0 || index >= m_ArgumentCount)
			return false;
		return lua_type(static_cast<lua_State*>(m_Lua), index + 1) == LUA_TNUMBER;
	}

	bool ScriptCall::IsString(int index) const
	{
		if (m_Lua == nullptr || index < 0 || index >= m_ArgumentCount)
			return false;
		return lua_type(static_cast<lua_State*>(m_Lua), index + 1) == LUA_TSTRING;
	}

	bool ScriptCall::IsBoolean(int index) const
	{
		if (m_Lua == nullptr || index < 0 || index >= m_ArgumentCount)
			return false;
		return lua_type(static_cast<lua_State*>(m_Lua), index + 1) == LUA_TBOOLEAN;
	}

	double ScriptCall::GetNumber(int index) const
	{
		if (!IsNumber(index))
			return 0.0;
		return static_cast<double>(lua_tonumber(static_cast<lua_State*>(m_Lua), index + 1));
	}

	std::int64_t ScriptCall::GetInteger(int index) const
	{
		if (!IsNumber(index))
			return 0;
		return static_cast<std::int64_t>(lua_tointeger(static_cast<lua_State*>(m_Lua), index + 1));
	}

	bool ScriptCall::GetBoolean(int index) const
	{
		if (!IsBoolean(index))
			return false;
		return lua_toboolean(static_cast<lua_State*>(m_Lua), index + 1) != 0;
	}

	std::string ScriptCall::GetString(int index) const
	{
		if (!IsString(index))
			return {};

		std::size_t length = 0;
		const char* text = lua_tolstring(static_cast<lua_State*>(m_Lua), index + 1, &length);
		if (text == nullptr)
			return {};
		return std::string(text, length);
	}

	std::string ScriptCall::ToText(int index) const
	{
		if (m_Lua == nullptr || index < 0 || index >= m_ArgumentCount)
			return {};
		auto* lua = static_cast<lua_State*>(m_Lua);
		std::size_t length = 0;
		const char* text = luaL_tolstring(lua, index + 1, &length);
		std::string result(text != nullptr ? text : "", text != nullptr ? length : 0);
		lua_pop(lua, 1);
		return result;
	}

	void ScriptCall::PushNumber(double value)
	{
		if (m_Lua == nullptr)
			return;
		lua_pushnumber(static_cast<lua_State*>(m_Lua), value);
		++m_ResultCount;
	}

	void ScriptCall::PushInteger(std::int64_t value)
	{
		if (m_Lua == nullptr)
			return;
		lua_pushinteger(static_cast<lua_State*>(m_Lua), static_cast<lua_Integer>(value));
		++m_ResultCount;
	}

	void ScriptCall::PushBoolean(bool value)
	{
		if (m_Lua == nullptr)
			return;
		lua_pushboolean(static_cast<lua_State*>(m_Lua), value ? 1 : 0);
		++m_ResultCount;
	}

	void ScriptCall::PushString(std::string_view value)
	{
		if (m_Lua == nullptr)
			return;
		lua_pushlstring(static_cast<lua_State*>(m_Lua), value.data(), value.size());
		++m_ResultCount;
	}

	void ScriptCall::PushNil()
	{
		if (m_Lua == nullptr)
			return;
		lua_pushnil(static_cast<lua_State*>(m_Lua));
		++m_ResultCount;
	}

	ScriptHost::ScriptHost() : m_State(std::make_unique<State>())
	{
		m_State->Lua = luaL_newstate();
		TN_CORE_ASSERT(m_State->Lua != nullptr, "Lua failed to create a state");
		if (m_State->Lua != nullptr)
		{
			luaL_openlibs(m_State->Lua);
			lua_pushcfunction(m_State->Lua, &LogPrint);
			lua_setglobal(m_State->Lua, "print");
		}
	}

	ScriptHost::~ScriptHost()
	{
		if (m_State != nullptr && m_State->Lua != nullptr)
			lua_close(m_State->Lua);
	}

	std::optional<double> ScriptHost::EvaluateNumber(std::string_view chunk)
	{
		lua_State* lua = m_State->Lua;
		if (lua == nullptr)
			return std::nullopt;

		if (luaL_loadbuffer(lua, chunk.data(), chunk.size(), "chunk") != LUA_OK)
		{
			lua_pop(lua, 1);
			return std::nullopt;
		}

		if (lua_pcall(lua, 0, 1, 0) != LUA_OK)
		{
			lua_pop(lua, 1);
			return std::nullopt;
		}

		if (lua_type(lua, -1) != LUA_TNUMBER)
		{
			lua_pop(lua, 1);
			return std::nullopt;
		}

		const double value = static_cast<double>(lua_tonumber(lua, -1));
		lua_pop(lua, 1);
		return value;
	}

	bool ScriptHost::BindNatives(std::span<const ScriptBinding> bindings)
	{
		lua_State* lua = m_State->Lua;
		if (lua == nullptr)
			return false;

		for (const ScriptBinding& binding : bindings)
		{
			if (binding.Name.empty() || binding.Function == nullptr)
			{
				m_State->LastError = "Script binding is missing a name or a function";
				return false;
			}
		}

		StackScope scope(lua);
		lua_getglobal(lua, "Tension");
		if (!lua_istable(lua, -1))
		{
			lua_pop(lua, 1);
			lua_newtable(lua);
		}

		for (const ScriptBinding& binding : bindings)
		{
			const std::string name(binding.Name);
			std::unique_ptr<NativeBinding>& stored = m_State->Natives[name];
			if (stored == nullptr)
				stored = std::make_unique<NativeBinding>();
			stored->Function = binding.Function;
			stored->UserData = binding.UserData;

			lua_pushlightuserdata(lua, stored.get());
			lua_pushcclosure(lua, &NativeInvoker::Thunk, 1);
			lua_setfield(lua, -2, name.c_str());
		}

		lua_setglobal(lua, "Tension");
		m_State->LastError.clear();
		return true;
	}

	std::optional<std::uint64_t> ScriptHost::LoadScript(std::string_view source, std::string_view name)
	{
		lua_State* lua = m_State->Lua;
		if (lua == nullptr)
			return std::nullopt;

		if (source.empty())
		{
			m_State->LastError = "Script source is empty";
			return std::nullopt;
		}

		StackScope scope(lua);
		lua_newtable(lua);
		lua_newtable(lua);
		lua_pushglobaltable(lua);
		lua_setfield(lua, -2, "__index");
		lua_setmetatable(lua, -2);

		const std::string chunkName = "@" + std::string(name.empty() ? std::string_view("script") : name);
		if (luaL_loadbuffer(lua, source.data(), source.size(), chunkName.c_str()) != LUA_OK)
		{
			m_State->LastError = LuaString(lua, -1);
			return std::nullopt;
		}

		// Chunks read and write globals through the _ENV upvalue. Point it at the new environment
		// so two scripts can define the same functions without replacing each other.
		lua_pushvalue(lua, -2);
		if (lua_setupvalue(lua, -2, 1) == nullptr)
		{
			m_State->LastError = "Script chunk has no environment";
			return std::nullopt;
		}

		if (lua_pcall(lua, 0, 0, 0) != LUA_OK)
		{
			m_State->LastError = LuaString(lua, -1);
			return std::nullopt;
		}

		const int reference = luaL_ref(lua, LUA_REGISTRYINDEX);
		if (reference == LUA_NOREF || reference == LUA_REFNIL)
		{
			m_State->LastError = "Script environment could not be stored";
			return std::nullopt;
		}

		m_State->LastError.clear();
		return static_cast<std::uint64_t>(reference);
	}

	void ScriptHost::ReleaseScript(std::uint64_t script)
	{
		lua_State* lua = m_State->Lua;
		if (lua == nullptr || script == 0 || script > static_cast<std::uint64_t>(std::numeric_limits<int>::max()))
			return;

		luaL_unref(lua, LUA_REGISTRYINDEX, static_cast<int>(script));
	}

	bool ScriptHost::HasFunction(std::uint64_t script, std::string_view name)
	{
		lua_State* lua = m_State->Lua;
		if (lua == nullptr)
			return false;

		StackScope scope(lua);
		if (!PushEnvironment(lua, script))
			return false;

		const std::string field(name);
		lua_getfield(lua, -1, field.c_str());
		return lua_type(lua, -1) == LUA_TFUNCTION;
	}

	void ScriptHost::SetInteger(std::uint64_t script, std::string_view name, std::int64_t value)
	{
		lua_State* lua = m_State->Lua;
		if (lua == nullptr)
			return;

		StackScope scope(lua);
		if (!PushEnvironment(lua, script))
			return;

		const std::string field(name);
		lua_pushinteger(lua, static_cast<lua_Integer>(value));
		lua_setfield(lua, -2, field.c_str());
	}

	std::optional<double> ScriptHost::GetNumber(std::uint64_t script, std::string_view name)
	{
		lua_State* lua = m_State->Lua;
		if (lua == nullptr)
			return std::nullopt;

		StackScope scope(lua);
		if (!PushEnvironment(lua, script))
			return std::nullopt;

		const std::string field(name);
		lua_getfield(lua, -1, field.c_str());
		if (lua_type(lua, -1) != LUA_TNUMBER)
			return std::nullopt;
		return static_cast<double>(lua_tonumber(lua, -1));
	}

	bool ScriptHost::Call(std::uint64_t script, std::string_view name)
	{
		return CallWithArgument(script, name, nullptr);
	}

	bool ScriptHost::Call(std::uint64_t script, std::string_view name, double argument)
	{
		return CallWithArgument(script, name, &argument);
	}

	bool ScriptHost::CallWithArgument(std::uint64_t script, std::string_view name, const double* argument)
	{
		lua_State* lua = m_State->Lua;
		if (lua == nullptr)
		{
			m_State->LastError = "Script state is closed";
			return false;
		}

		StackScope scope(lua);
		if (!PushEnvironment(lua, script))
		{
			m_State->LastError = "Script does not exist";
			return false;
		}

		const std::string field(name);
		lua_getfield(lua, -1, field.c_str());
		if (lua_type(lua, -1) != LUA_TFUNCTION)
			return true;

		lua_pushcfunction(lua, &Traceback);
		lua_insert(lua, -2);
		const int handler = lua_gettop(lua) - 1;

		int argumentCount = 0;
		if (argument != nullptr)
		{
			lua_pushnumber(lua, *argument);
			argumentCount = 1;
		}

		if (lua_pcall(lua, argumentCount, 0, handler) != LUA_OK)
		{
			m_State->LastError = LuaString(lua, -1);
			return false;
		}

		m_State->LastError.clear();
		return true;
	}

	const std::string& ScriptHost::GetLastError() const
	{
		return m_State->LastError;
	}

} // namespace Tension
