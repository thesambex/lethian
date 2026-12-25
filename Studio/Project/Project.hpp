#pragma once

#include <filesystem>
#include <optional>

[[nodiscard]] std::optional<std::filesystem::path> OpenProject();
