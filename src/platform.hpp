#pragma once

#include <filesystem>
#include <string>
#include <vector>

namespace host {

int run(const std::vector<std::string>& args);
std::string clangPath();
std::filesystem::path makeTempDir(const std::filesystem::path& parent);
bool executable(const std::filesystem::path& path);

} // namespace host
