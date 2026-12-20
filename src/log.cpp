#include "log.hpp"
#include "core/branding.hpp"
#include <windows.h>
#include <fstream>
#include <mutex>
#include <chrono>
#include <ctime>
#include <iomanip>
#include <iterator>

namespace iv {
std::filesystem::path gameDirectory() {
    wchar_t file[32768]{};
    const auto size = GetModuleFileNameW(nullptr,file,static_cast<DWORD>(std::size(file)));
    if (!size || size >= std::size(file)) return std::filesystem::current_path();
    return std::filesystem::path(file).parent_path();
}
void log(const std::string& text) {
    static std::mutex mutex;
    std::lock_guard lock(mutex);
    OutputDebugStringA(("[Aurora IV] " + text + "\n").c_str());
    try {
        std::ofstream file(branding::dataFile(gameDirectory(),branding::File::Log),std::ios::app);
        const auto t = std::chrono::system_clock::to_time_t(std::chrono::system_clock::now());
        std::tm tm{};
        localtime_s(&tm,&t);
        file << std::put_time(&tm,"%Y-%m-%d %H:%M:%S") << " | " << text << '\n';
    } catch (...) { /* diagnostics must never stop the script */ }
}
}
