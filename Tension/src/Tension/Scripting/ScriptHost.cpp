#include "Tension/Scripting/ScriptHost.h"

#include "Tension/Core/Assert.h"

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

	struct ScriptHost::State
	{
		lua_State* Lua = nullptr;
	};

	ScriptHost::ScriptHost() : m_State(std::make_unique<State>())
	{
		m_State->Lua = luaL_newstate();
		TN_CORE_ASSERT(m_State->Lua != nullptr, "Lua failed to create a state");
		if (m_State->Lua != nullptr)
			luaL_openlibs(m_State->Lua);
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

} // namespace Tension
