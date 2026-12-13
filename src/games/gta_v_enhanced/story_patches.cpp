#include "games/gta_v_enhanced/story_patches.hpp"

namespace aurora::enhanced::story_patches {

const std::vector<Definition>& definitions() {
    // Empty by design. Add verified entries here, e.g.:
    //   {"name", joaat_hash, "AA BB ? CC", 0, {0x2E, 0x00, 0x00}, "build id", "what it does"},
    static const std::vector<Definition> table{};
    return table;
}

Result Registry::add(const Definition& d) {
    if (d.name.empty() || d.signature.empty() || d.replacement.empty() || d.verified_build.empty())
        return {Error::InvalidDefinition, script::PatchError::InvalidArgument};
    if (ids_.count(d.name)) return {Error::Duplicate, script::PatchError::DuplicateName};
    const auto added = manager_.add(d.script_hash, d.name, d.signature, d.offset, d.replacement);
    if (!added) return {Error::Manager, added.error};
    ids_.emplace(d.name, Entry{added.id, false});
    return {};
}

std::size_t Registry::add_all() {
    std::size_t ok = 0;
    for (const auto& d : definitions()) if (add(d)) ++ok;
    return ok;
}

Result Registry::enable(std::string_view name) {
    const auto it = ids_.find(std::string(name));
    if (it == ids_.end()) return {Error::NotRegistered, script::PatchError::NotFound};
    const auto e = manager_.set_enabled(it->second.id, true);
    if (e != script::PatchError::Ok) return {Error::Manager, e};
    it->second.enabled = true;
    return {};
}

Result Registry::disable(std::string_view name) {
    const auto it = ids_.find(std::string(name));
    if (it == ids_.end()) return {Error::NotRegistered, script::PatchError::NotFound};
    const auto e = manager_.set_enabled(it->second.id, false);
    if (e != script::PatchError::Ok) return {Error::Manager, e};
    it->second.enabled = false;
    return {};
}

bool Registry::enabled(std::string_view name) const {
    const auto it = ids_.find(std::string(name));
    return it != ids_.end() && it->second.enabled;
}

bool Registry::contains(std::string_view name) const { return ids_.count(std::string(name)) != 0; }

Registry& registry() {
    static Registry instance(script::manager());
    return instance;
}

std::size_t register_all() { return registry().add_all(); }

}
