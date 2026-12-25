#pragma once

#include <array>
#include <cstddef>
#include <string>

#include "../CoreApi.hpp"

namespace leth
{
	enum class TextureSlot
	{
		Albedo,
		Normal,
		Specular,
		Emissive
	};

	struct LETH_CORE_API TextureSources
	{
		std::string albedo;
		std::string normal;
		std::string specular;
		std::string emissive;
	};

	struct TextureSlotInfo
	{
		TextureSlot slot;
		const char *name;
		std::string TextureSources::*path;
	};

	inline constexpr std::array kTextureSlots = {
		TextureSlotInfo{TextureSlot::Albedo, "albedo", &TextureSources::albedo},
		TextureSlotInfo{TextureSlot::Normal, "normal", &TextureSources::normal},
		TextureSlotInfo{TextureSlot::Specular, "specular", &TextureSources::specular},
		TextureSlotInfo{TextureSlot::Emissive, "emissive", &TextureSources::emissive}};
} // namespace leth
