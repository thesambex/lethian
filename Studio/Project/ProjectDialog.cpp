#include <Windows.h>
#include <shellapi.h>
#include <shobjidl.h>

#include <string_view>

#include "ProjectDialog.hpp"

std::optional<std::filesystem::path> GetProjectArgument()
{
	int count = 0;
	wchar_t **arguments = CommandLineToArgvW(GetCommandLineW(), &count);
	if (!arguments)
		return std::nullopt;

	std::optional<std::filesystem::path> project;
	for (int i = 1; i + 1 < count; ++i)
	{
		if (std::wstring_view(arguments[i]) == L"--project")
			project = arguments[i + 1];
	}

	LocalFree(arguments);
	return project;
}

std::optional<std::filesystem::path> ShowOpenProjectDialog(void *owner)
{
	const HRESULT initialized = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);

	std::optional<std::filesystem::path> file;
	IFileOpenDialog *dialog = nullptr;

	if (SUCCEEDED(CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&dialog))))
	{
		constexpr COMDLG_FILTERSPEC filter{L"Lethian project (Game.json)", L"Game.json"};
		dialog->SetFileTypes(1, &filter);
		dialog->SetOptions(FOS_FORCEFILESYSTEM | FOS_FILEMUSTEXIST | FOS_NOCHANGEDIR);
		dialog->SetTitle(L"Open project");

		IShellItem *item = nullptr;
		if (SUCCEEDED(dialog->Show(static_cast<HWND>(owner))) && SUCCEEDED(dialog->GetResult(&item)))
		{
			wchar_t *path = nullptr;
			if (SUCCEEDED(item->GetDisplayName(SIGDN_FILESYSPATH, &path)))
			{
				file = path;
				CoTaskMemFree(path);
			}
			item->Release();
		}
		dialog->Release();
	}

	if (SUCCEEDED(initialized))
		CoUninitialize();

	return file;
}
