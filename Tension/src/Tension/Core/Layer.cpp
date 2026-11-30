#include "Tension/Core/Layer.h"

namespace Tension
{

	Layer::Layer(std::string name) : m_Name(std::move(name)) {}

	Layer::~Layer() = default;

} // namespace Tension
