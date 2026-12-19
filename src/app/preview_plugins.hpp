#pragma once
#include "plugins/plugin_port.hpp"
#include "plugins/plugin_api.h"
#include <windows.h>
#include <shellapi.h>
#include <filesystem>
#include <stdexcept>
#include <utility>
namespace aurora {

class PreviewPlugins final : public PluginPort {
    std::filesystem::path approved_;
    HMODULE module_ = nullptr;
    bool running_ = false;
    AuroraPluginV1 api_{};
    PluginInfo info_{"approved", "", "User-approved standalone extension", false};
public:
    PreviewPlugins() = default;
    PreviewPlugins(const PreviewPlugins&) = delete;
    PreviewPlugins& operator=(const PreviewPlugins&) = delete;
    ~PreviewPlugins() override {
        if (module_) { std::string ignored; unload("approved", ignored); }
    }
    void approve_from_command_line(HWND owner) {
        int argc = 0;
        auto argv = CommandLineToArgvW(GetCommandLineW(), &argc);
        if (!argv) return;
        std::filesystem::path candidate;
        if (argc == 3 && std::wstring_view(argv[1]) == L"--plugin") candidate = argv[2];
        LocalFree(argv);
        if (candidate.empty()) return;
        std::error_code ec;
        if (!candidate.is_absolute() || candidate.native().starts_with(L"\\\\"))
            throw std::runtime_error("Plugin must be an absolute local DLL path");
        candidate = std::filesystem::canonical(candidate, ec);
        if (ec || !std::filesystem::is_regular_file(candidate, ec) || ec ||
            _wcsicmp(candidate.extension().c_str(), L".dll") != 0 ||
            candidate.native().starts_with(L"\\\\"))
            throw std::runtime_error("Plugin must be an existing local DLL");
        const auto prompt = std::wstring(L"Allow this trusted native extension in this standalone preview session?\n\n") +
            candidate.native() + L"\n\nNative DLL code runs outside Lua's sandbox. Only approve code you trust.";
        if (MessageBoxW(owner, prompt.c_str(), L"Aurora native extension", MB_YESNO | MB_ICONWARNING | MB_DEFBUTTON2) == IDYES)
            approved_ = std::move(candidate);
    }
    bool load(std::string_view name, std::string& error) override {
        if (name != "approved" || approved_.empty()) { error = "No matching host-approved plugin"; return false; }
        if (module_) { if (running_) return true; error = "Previous plugin start or shutdown failed; unload first"; return false; }

        HMODULE mod = LoadLibraryExW(approved_.c_str(), nullptr, LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR | LOAD_LIBRARY_SEARCH_SYSTEM32);
        if (!mod) { error = "Windows could not load the approved DLL"; return false; }
        auto query = reinterpret_cast<AuroraPluginQueryV1>(GetProcAddress(mod, "aurora_plugin_query_v1"));
        AuroraPluginV1 candidate{};
        if (!query || query(&candidate, sizeof(candidate)) != 1 || candidate.abi != AURORA_PLUGIN_ABI ||
            candidate.size != sizeof(candidate) || !candidate.start || !candidate.stop) {
            FreeLibrary(mod); error = "Unsupported Aurora plugin ABI"; return false;
        }
        candidate.version[sizeof(candidate.version)-1] = '\0';
        candidate.description[sizeof(candidate.description)-1] = '\0';
        if (candidate.start() != 1) {

            if (candidate.stop() == 1) FreeLibrary(mod);
            else { module_ = mod; api_ = candidate; info_.loaded = true; }
            error = "Plugin start failed"; return false;
        }
        module_ = mod; api_ = candidate; running_ = true;
        info_.version = api_.version; info_.description = api_.description; info_.loaded = true;
        return true;
    }
    bool unload(std::string_view name, std::string& error) override {
        if (name != "approved" || !module_) { error = "Plugin is not loaded"; return false; }
        if (api_.stop() != 1) { running_ = false; error = "Plugin refused safe shutdown; left loaded"; return false; }
        running_ = false;
        if (!FreeLibrary(module_)) { error = "Windows could not unload plugin"; return false; }
        module_ = nullptr; api_ = {}; info_.loaded = false; return true;
    }
    std::vector<PluginInfo> list() const override {
        if (approved_.empty()) return {};
        return {info_};
    }
};
}
