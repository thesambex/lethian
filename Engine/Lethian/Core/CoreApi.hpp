#pragma once

#ifdef ENABLE_DLL
#ifdef _WIN32
#ifdef LETH_CORE_EXPORTS
#define LETH_CORE_API __declspec(dllexport)
#else
#define LETH_CORE_API __declspec(dllimport)
#endif // LETH_CORE_EXPORTS
#else
#define LETH_CORE_API __attribute__((visibility("default")))
#endif // _WIN32
#else
#define LETH_CORE_API
#endif // ENABLE_DLL
