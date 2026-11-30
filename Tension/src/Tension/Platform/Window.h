#pragma once

#include <cstdint>
#include <memory>
#include <string>

namespace Tension
{

	struct WindowSpec
	{
		std::string Title = "Tension";
		std::uint32_t Width = 1280;
		std::uint32_t Height = 720;
	};

	class Window
	{
	public:
		virtual ~Window() = default;

		virtual void PollEvents() = 0;
		virtual bool ShouldClose() const = 0;
		virtual std::uint32_t GetWidth() const = 0;
		virtual std::uint32_t GetHeight() const = 0;
		virtual void* GetNativeHandle() const = 0;

		static std::unique_ptr<Window> Create(const WindowSpec& spec);
	};

} // namespace Tension
