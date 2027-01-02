#pragma once
// JSON, paths and files: SDK helpers CPS and C++ plugins compile.
#include "json.hpp"
#include <filesystem>
#include <string>

namespace cps {
using Json = nlohmann::json;
namespace fs = std::filesystem;

std::string lower(std::string value);
std::string upper(std::string value);
// UTF-8 with '/' separators.
std::string path_text(const fs::path&);
fs::path utf8_path(const std::string&);
std::string text(const Json&, const char*, std::string fallback = {});
std::string read_file(const fs::path&);
// Through a temporary file, so a crash never leaves half a file.
void atomic_write(const fs::path&, const Json&);
} // namespace cps
