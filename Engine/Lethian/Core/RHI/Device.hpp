#pragma once

#include <memory>
#include <vector>

namespace leth
{
	template <typename TP, typename TL> class ADevice
	{
	public:
		const TP &GetPhysicalDevice() const
		{
			return physicalDevice;
		}

		const TL &GetLogicalDevice() const
		{
			return logicalDevice;
		}

	protected:
		TP physicalDevice;
		TL logicalDevice;
	};
} // namespace leth
