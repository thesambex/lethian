#include "ShaderRegistry.hpp"

namespace leth
{
	ShaderRegistry &ShaderRegistry::Get()
	{
		static ShaderRegistry registry;
		return registry;
	}

	void ShaderRegistry::Register(const ShaderSpec &spec)
	{
		if (spec.name.empty())
			return;

		if (m_Shaders.contains(spec.name))
			return;

		m_Shaders.emplace(spec.name, spec);
	}
} // namespace leth
