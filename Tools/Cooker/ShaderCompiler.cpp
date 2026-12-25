#include "ShaderCompiler.hpp"

#include <array>
#include <cstdlib>
#include <stdexcept>
#include <utility>

#include <Lethian/Core/Utils/Logger.hpp>

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <Windows.h>

#include "PathUtils.hpp"

namespace
{
	constexpr std::array<std::pair<std::string_view, const char *>, 3> kStages = {
		{{".vert.slang", "vertex"}, {".frag.slang", "fragment"}, {".comp.slang", "compute"}}};

	std::filesystem::path FindCompiler()
	{
		std::array<wchar_t, 32768> buffer{};

		if (GetEnvironmentVariableW(L"VULKAN_SDK", buffer.data(), static_cast<DWORD>(buffer.size())) != 0)
		{
			const std::filesystem::path compiler = std::filesystem::path(buffer.data()) / "Bin" / "slangc.exe";
			if (std::filesystem::exists(compiler))
				return compiler;
		}

		if (SearchPathW(nullptr, L"slangc.exe", nullptr, static_cast<DWORD>(buffer.size()), buffer.data(), nullptr) != 0)
			return buffer.data();

		throw std::runtime_error("slangc was not found, install the Vulkan SDK");
	}

	DWORD Run(const std::filesystem::path &program, std::wstring command, std::string &log)
	{
		SECURITY_ATTRIBUTES security{.nLength = sizeof(SECURITY_ATTRIBUTES), .bInheritHandle = TRUE};
		HANDLE readPipe = nullptr;
		HANDLE writePipe = nullptr;
		if (!CreatePipe(&readPipe, &writePipe, &security, 0))
			throw std::runtime_error("failed to create the slangc output pipe");
		SetHandleInformation(readPipe, HANDLE_FLAG_INHERIT, 0);

		STARTUPINFOW startup{.cb = sizeof(STARTUPINFOW), .dwFlags = STARTF_USESTDHANDLES};
		startup.hStdOutput = writePipe;
		startup.hStdError = writePipe;

		PROCESS_INFORMATION process{};
		const BOOL isStarted = CreateProcessW(program.c_str(), command.data(), nullptr, nullptr, TRUE, CREATE_NO_WINDOW,
											  nullptr, nullptr, &startup, &process);
		CloseHandle(writePipe);

		if (!isStarted)
		{
			CloseHandle(readPipe);
			throw std::runtime_error("failed to start slangc");
		}

		std::array<char, 4096> chunk;
		DWORD read = 0;
		while (ReadFile(readPipe, chunk.data(), static_cast<DWORD>(chunk.size()), &read, nullptr) && read > 0)
			log.append(chunk.data(), read);

		WaitForSingleObject(process.hProcess, INFINITE);

		DWORD exitCode = 1;
		GetExitCodeProcess(process.hProcess, &exitCode);

		CloseHandle(process.hThread);
		CloseHandle(process.hProcess);
		CloseHandle(readPipe);
		return exitCode;
	}
} // namespace

std::optional<std::string> GetShaderStage(std::string_view path)
{
	for (const auto &[extension, stage] : kStages)
	{
		if (path.ends_with(extension))
			return stage;
	}
	return std::nullopt;
}

void CompileShader(const std::filesystem::path &input, const std::string &stage, const std::filesystem::path &output)
{
	const std::filesystem::path compiler = FindCompiler();
	const std::wstring command = L"\"" + compiler.wstring() + L"\" \"" + input.wstring() +
								 L"\" -target spirv -entry main -stage " + std::wstring(stage.begin(), stage.end()) +
								 L" -o \"" + output.wstring() + L"\"";

	std::string log;
	if (Run(compiler, command, log) != 0)
		throw std::runtime_error(log.empty() ? "slangc failed" : log);

	if (!log.empty())
		LETH_LOG_WARN("[Cook] {}: {}", ToUtf8(input.filename()), log);
}
