#pragma once
#include <string>
#include <filesystem>
namespace iv {
void log(const std::string& text);
std::filesystem::path gameDirectory();
}
