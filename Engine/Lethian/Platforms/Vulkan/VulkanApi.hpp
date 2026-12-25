#pragma once

#ifdef ENABLE_DLL
#ifdef _WIN32
#ifdef LETH_VULKAN_EXPORTS
#define LETH_VULKAN_API __declspec(dllexport)
#else
#define LETH_VULKAN_API __declspec(dllimport)
#endif // LETH_VULKAN_EXPORTS
#else
#define LETH_VULKAN_API __attribute__((visibility("default")))
#endif // _WIN32
#else
#define LETH_VULKAN_API
#endif // ENABLE_DLL
