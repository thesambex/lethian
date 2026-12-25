#pragma once

#include <filesystem>
#include <optional>

[[nodiscard]] std::optional<std::filesystem::path> GetProjectArgument();
[[nodiscard]] std::optional<std::filesystem::path> ShowOpenProjectDialog(void *owner);
