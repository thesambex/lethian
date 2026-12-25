#pragma once

#include <filesystem>
#include <optional>
#include <string>
#include <string_view>

[[nodiscard]] std::optional<std::string> GetShaderStage(std::string_view path);

void CompileShader(const std::filesystem::path &input, const std::string &stage, const std::filesystem::path &output);
