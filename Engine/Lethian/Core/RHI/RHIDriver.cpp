#include "RHIDriver.hpp"

#include "../Assets/Image.hpp"
#include "../Assets/Texture.hpp"

namespace leth
{
	ARHIDriver::ARHIDriver(ADisplay *display) : display(display)
	{
	}

	TextureHandle ARHIDriver::CreateTexture(const Image &image)
	{
		return CreateTexture(TextureData{.format = TextureFormat::Rgba8Srgb,
										 .width = image.width,
										 .height = image.height,
										 .data = image.pixels});
	}
} // namespace leth
