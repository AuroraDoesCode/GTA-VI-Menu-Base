#include "games/rdr2/entry.hpp"
#include "games/rdr2/backend.hpp"
#include "games/rdr2/native_gameplay_adapter.hpp"
#include <string_view>
#include <cstdio>
namespace aurora {
namespace {
rdr2::Backend backend;
std::mutex provider_mutex;
std::thread::id provider_owner;
void (*stop_hook)() noexcept = nullptr;
void (*provider_log)(const char*) noexcept = nullptr;
}
void set_rdr2_stop_hook(void (*hook)() noexcept) noexcept { stop_hook = hook; }
rdr2::Backend& rdr2_backend() noexcept { return backend; }
GamePort& rdr2_game_bridge() noexcept { return rdr2_backend(); }
void initialise_rdr2_game_bridge(const char* mode, void (*log)(const char*) noexcept) noexcept {
    std::lock_guard lock(provider_mutex);
    provider_log = log;
    const bool composition_ui = mode && (std::string_view(mode) == "composition-ui" || std::string_view(mode) == "composition-ui-native");
    if (!composition_ui && provider_owner != std::thread::id{}) {
        backend.detach(); rdr2::typed::NativeTable::unbind(); provider_owner = {};
    }
    backend.start(composition_ui);
    if (log) {
        const bool native_requested = mode && std::string_view(mode) == "composition-ui-native";
        log(native_requested ? "RDR2 backend selected: composition UI ready; awaiting live provider startup"
            : composition_ui ? "RDR2 backend selected: composition UI only; no gameplay adapter"
                             : "RDR2 backend selected: standalone preview available; no gameplay adapter");
    }
}
bool bind_rdr2_native_provider(const rdr2::typed::Resolver& resolver, rdr2::SessionProbe probe) noexcept {
    std::lock_guard lock(provider_mutex);
    using namespace rdr2::typed;
    if (provider_owner != std::thread::id{} || !probe || !resolver.fix_vectors || !NativeTable::registration_complete(resolver)) return false;
    try {
        auto adapter = std::make_shared<rdr2::NativeGameplayAdapter>(probe);
        auto summary = NativeTable::bind(resolver);
        NativeInvoker::reset_fault();

        using I = NativeIndex;
        constexpr I required[] = {I::PLAYER_PED_ID,I::DOES_ENTITY_EXIST,I::GET_ENTITY_HEALTH,I::GET_ENTITY_MAX_HEALTH,I::GET_ENTITY_COORDS,I::GET_ENTITY_HEADING};
        bool ready = summary.usable > 0;
        for (auto i : GameChecks::rdr2_session_natives<I>()) ready = ready && NativeTable::usable(static_cast<std::size_t>(i));
        for (auto i : required) ready = ready && NativeTable::usable(static_cast<std::size_t>(i));
        if (!ready || !backend.attach(std::move(adapter))) { NativeTable::unbind(); return false; }
        provider_owner = std::this_thread::get_id();
        if (provider_log) {
            char message[160];
            std::snprintf(message, sizeof(message), "RDR2 native table: %zu definitions, %zu resolved, %zu missing", summary.total, summary.usable, summary.missing);
            provider_log(message);
        }
        return true;
    } catch (...) { NativeTable::unbind(); return false; }
}
void tick_rdr2_native_provider() noexcept {
    std::lock_guard lock(provider_mutex);
    if (provider_owner == std::this_thread::get_id()) backend.tick();
}
void stop_rdr2_game_bridge() noexcept {
    if (stop_hook) stop_hook();
    std::lock_guard lock(provider_mutex);
    backend.stop();
    provider_log = nullptr;
    if (provider_owner != std::thread::id{}) { rdr2::typed::NativeTable::unbind(); provider_owner = {}; }
}
}
