#pragma once
// Story-mode script patch definitions for the Enhanced backend.
//
// This is the ONLY place bytecode patch payloads should be declared. The table
// returned by definitions() is intentionally EMPTY: no payload ships until it has
// been verified by hand against a real offline build (see docs/guides/STORY_PATCHES.md).
//
// Registering a definition does not apply it. A patch only runs when it is enabled
// AND the VM callback passes offline_session_confirmed() (native_provider.cpp).
// Do not add online-script payloads, anti-cheat/telemetry changes or any way to
// bypass the offline session gate.
#include "games/gta_v_enhanced/script_patches.hpp"

#include <cstdint>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace aurora::enhanced::story_patches {

struct Definition {
    std::string name;                    // unique, stable identifier (e.g. "example_patch")
    std::uint32_t script_hash{};         // joaat of the target script
    std::string signature;               // hex pattern, '?' wildcards; must match exactly once
    std::int32_t offset{};               // added to the match position
    std::vector<std::uint8_t> replacement;
    std::string verified_build;          // required: build/version this was verified against
    std::string notes;                   // what the patched logic does in story mode
};

enum class Error : std::uint8_t { Ok, InvalidDefinition, Duplicate, NotRegistered, Manager };

struct Result {
    Error error{Error::Ok};
    script::PatchError manager_error{script::PatchError::Ok};
    explicit operator bool() const noexcept { return error == Error::Ok; }
};

// Compile-time table of verified definitions. Empty by design.
const std::vector<Definition>& definitions();

class Registry {
public:
    explicit Registry(script::PatchManager& manager) noexcept : manager_(manager) {}
    // Validates and registers one definition, disabled. Requires name, non-empty
    // signature/replacement and a verified_build string.
    Result add(const Definition& definition);
    // Registers every entry of definitions(); returns the number that succeeded.
    std::size_t add_all();
    Result enable(std::string_view name);
    Result disable(std::string_view name);
    bool enabled(std::string_view name) const;
    bool contains(std::string_view name) const;
    std::size_t size() const noexcept { return ids_.size(); }

private:
    struct Entry { std::uint64_t id{}; bool enabled{}; };
    script::PatchManager& manager_;
    std::unordered_map<std::string, Entry> ids_;
};

// Process-wide registry bound to script::manager().
Registry& registry();
// Convenience: registry().add_all(). Safe to call once the provider is installed.
std::size_t register_all();

}
