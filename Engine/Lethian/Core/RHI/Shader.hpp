#pragma once

#include <string_view>

#include "../CoreApi.hpp"

namespace leth
{
	enum class ShaderStage
	{
		Vertex,
		Fragment
	};

	struct LETH_CORE_API ShaderSpec
	{
		ShaderStage stage;
		std::string_view name;
	};

	class LETH_CORE_API AShader
	{
	public:
		AShader(const ShaderSpec &spec);
		~AShader() = default;

		const ShaderSpec &GetSpec() const
		{
			return spec;
		}

	protected:
		ShaderSpec spec{};
	};
} // namespace leth
