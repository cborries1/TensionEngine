#pragma once

#include <chrono>

namespace Tension
{

	class Timestep
	{
	public:
		explicit Timestep(float seconds = 0.0f);

		float GetSeconds() const
		{
			return m_Seconds;
		}
		float GetMilliseconds() const
		{
			return m_Seconds * 1000.0f;
		}

		operator float() const
		{
			return m_Seconds;
		}

	private:
		float m_Seconds = 0.0f;
	};

	class Timer
	{
	public:
		Timer();

		Timestep Tick();

	private:
		std::chrono::steady_clock::time_point m_Last;
	};

} // namespace Tension
