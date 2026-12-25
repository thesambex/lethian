#include <Windows.h>
#include <shellapi.h>
#include <shobjidl.h>

#include <string_view>

#include "Project.hpp"

static std::optional<std::filesystem::path> GetProjectArgument()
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

static std::optional<std::filesystem::path> PickFolder()
{
	const HRESULT initialized = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);

	std::optional<std::filesystem::path> folder;
	IFileOpenDialog *dialog = nullptr;

	if (SUCCEEDED(CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&dialog))))
	{
		dialog->SetOptions(FOS_PICKFOLDERS | FOS_FORCEFILESYSTEM | FOS_PATHMUSTEXIST);
		dialog->SetTitle(L"Open Lethian project");

		IShellItem *item = nullptr;
		if (SUCCEEDED(dialog->Show(nullptr)) && SUCCEEDED(dialog->GetResult(&item)))
		{
			wchar_t *path = nullptr;
			if (SUCCEEDED(item->GetDisplayName(SIGDN_FILESYSPATH, &path)))
			{
				folder = path;
				CoTaskMemFree(path);
			}
			item->Release();
		}
		dialog->Release();
	}

	if (SUCCEEDED(initialized))
		CoUninitialize();

	return folder;
}

std::optional<std::filesystem::path> OpenProject()
{
	auto project = GetProjectArgument();
	if (!project)
		project = PickFolder();
	if (!project)
		return std::nullopt;

	std::error_code error;
	if (!std::filesystem::is_directory(*project / "data", error))
	{
		const std::wstring message = L"The project has no \"data\" folder:\n" + project->wstring();
		MessageBoxW(nullptr, message.c_str(), L"Lethian Studio", MB_OK | MB_ICONERROR);
		return std::nullopt;
	}

	return project;
}
