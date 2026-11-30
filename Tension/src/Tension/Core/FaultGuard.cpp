#include "Tension/Core/FaultGuard.h"

#include <exception>
#include <format>
#include <utility>

#if defined(_WIN32)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

namespace Tension
{

	namespace
	{

		struct Invocation
		{
			void (*Function)(void*) = nullptr;
			void* Data = nullptr;
			std::string Error;
			bool Threw = false;
		};

		void Invoke(void* data)
		{
			auto* invocation = static_cast<Invocation*>(data);
			try
			{
				invocation->Function(invocation->Data);
			}
			catch (const std::exception& exception)
			{
				invocation->Error = exception.what();
				invocation->Threw = true;
			}
			catch (...)
			{
				invocation->Error = "Unknown exception";
				invocation->Threw = true;
			}
		}

#if defined(_WIN32)
		int RunStructured(void (*function)(void*), void* data)
		{
			__try
			{
				function(data);
				return 0;
			}
			__except (EXCEPTION_EXECUTE_HANDLER)
			{
				return static_cast<int>(GetExceptionCode());
			}
		}
#endif

	} // namespace

	bool FaultGuard::Run(void (*function)(void*), void* data, std::string& error)
	{
		if (function == nullptr)
		{
			error = "No function";
			return false;
		}

		Invocation invocation;
		invocation.Function = function;
		invocation.Data = data;

#if defined(_WIN32)
		const int code = RunStructured(&Invoke, &invocation);
		if (code != 0)
		{
			error = std::format("Structured exception {:#x}", static_cast<unsigned>(code));
			return false;
		}
#else
		Invoke(&invocation);
#endif

		if (invocation.Threw)
		{
			error = std::move(invocation.Error);
			return false;
		}

		error.clear();
		return true;
	}

} // namespace Tension
