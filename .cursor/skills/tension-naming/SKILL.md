---
name: tension-naming
description: Tension C++ naming rules, adapted from the Hazel naming section. Use when adding or renaming types, functions, files, variables, namespaces, or macros, and when reviewing names in a diff.
---

# Tension naming

Match the Hazel naming section: https://docs.hazelengine.com/HazelForEngineers/DeveloperGuide#naming

Types, functions, methods, enums, namespaces, and source file names are PascalCase. Local variables and parameters are camelCase. Private data members use `m_` and a capital letter. Static variables use `s_` and a capital letter.

Macros are `SCREAMING_SNAKE`. Tension macros use the `TN_` prefix. Macros that belong to the engine, rather than a game, use `TN_CORE_`.

```cpp
namespace Tension
{

	static int s_StaticInt = 0;

	class ExampleClass
	{
	public:
		void ThisIsMyFunction(int inputVariable)
		{
			m_MemberVariable = inputVariable;
			const std::string localVariable = std::to_string(inputVariable);
		}

	private:
		int m_MemberVariable = 0;
	};

}
```

## Files

- `Tension/src/Tension/Core/LayerStack.h` for a public engine type.
- `Tension/src/Platform/GLFW/GLFWWindow.cpp` for a platform implementation.
- One type per header when the type is a public engine concept. Small tightly coupled types may share a header (`Timestep` and `Timer`).

## Names that carry the domain

- `GraphicsContext`, `Window`, `ScriptHost`, `AudioDevice`, `LayerStack`, `ApplicationSpec`.
- Do not name a type after a mechanism (`Manager`, `Helper`, `Utils`) unless that word is the domain concept.
- Namespace the editor host as `Tension::Editor`. The runtime host stays in `Tension` until it grows its own types.

## Indentation

Tabs, width 4. Braces go on the next line for types, functions, and control statements. Pointers and references bind left: `Window* window`, `const ApplicationSpec& spec`. `.clang-format` is the source of truth. Run it on C++ files you edit.
