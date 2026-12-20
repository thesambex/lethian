#pragma once

#ifdef ENABLE_DLL
#ifdef _WIN32
#ifdef LETH_WINDOWS_EXPORTS
#define LETH_WINDOWS_API __declspec(dllexport)
#else
#define LETH_WINDOWS_API __declspec(dllimport)
#endif // LETH_WINDOWS_EXPORTS
#else
#define LETH_WINDOWS_API __attribute__((visibility("default")))
#endif // _WIN32
#else
#define LETH_WINDOWS_API
#endif // ENABLE_DLL
