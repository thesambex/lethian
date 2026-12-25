#pragma once

#include "../CoreApi.hpp"

namespace leth
{
	class ADisplay;

	class LETH_CORE_API ARHIDriver
	{
	public:
		ARHIDriver(ADisplay *display);
		virtual ~ARHIDriver() = default;

		[[nodiscard]] virtual bool Initialize() = 0;
		[[nodiscard]] virtual bool RenderFrame() = 0;

	protected:
		ADisplay *display = nullptr;
	};
} // namespace leth
