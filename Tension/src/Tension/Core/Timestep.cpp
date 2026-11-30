#include "Tension/Core/Timestep.h"

namespace Tension
{

	Timestep::Timestep(float seconds) : m_Seconds(seconds) {}

	Timer::Timer() : m_Last(std::chrono::steady_clock::now()) {}

	Timestep Timer::Tick()
	{
		const auto now = std::chrono::steady_clock::now();
		const std::chrono::duration<float> delta = now - m_Last;
		m_Last = now;
		return Timestep(delta.count());
	}

} // namespace Tension
