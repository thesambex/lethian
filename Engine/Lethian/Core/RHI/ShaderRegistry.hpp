#pragma once

#include <string_view>
#include <unordered_map>

#include "Shader.hpp"

namespace leth
{
	class LETH_CORE_API ShaderRegistry
	{
	public:
		ShaderRegistry() = default;
		ShaderRegistry(const ShaderRegistry &) = delete;
		ShaderRegistry &operator=(const ShaderRegistry &) = delete;
		ShaderRegistry(ShaderRegistry &&) = delete;
		ShaderRegistry &operator=(ShaderRegistry &&) = delete;

		static ShaderRegistry &Get();

		void Register(const ShaderSpec &spec);

		const std::unordered_map<std::string_view, ShaderSpec> &GetAll() const noexcept
		{
			return m_Shaders;
		}

		const ShaderSpec *Find(std::string_view name) const
		{
			auto it = m_Shaders.find(name);
			return (it != m_Shaders.end()) ? &it->second : nullptr;
		}

	private:
		std::unordered_map<std::string_view, ShaderSpec> m_Shaders;
	};
} // namespace leth
