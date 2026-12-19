#pragma once










#include "games/gta_v_enhanced/script_patches.hpp"

#include <cstdint>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace aurora::enhanced::story_patches {

struct Definition {
    std::string name;
    std::uint32_t script_hash{};
    std::string signature;
    std::int32_t offset{};
    std::vector<std::uint8_t> replacement;
    std::string verified_build;
    std::string notes;
};

enum class Error : std::uint8_t { Ok, InvalidDefinition, Duplicate, NotRegistered, Manager };

struct Result {
    Error error{Error::Ok};
    script::PatchError manager_error{script::PatchError::Ok};
    explicit operator bool() const noexcept { return error == Error::Ok; }
};


const std::vector<Definition>& definitions();

class Registry {
public:
    explicit Registry(script::PatchManager& manager) noexcept : manager_(manager) {}


    Result add(const Definition& definition);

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


Registry& registry();

std::size_t register_all();

}
