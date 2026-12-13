#pragma once
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

namespace aurora::enhanced::script {

struct ProgramView {
    std::uint32_t script_hash{};
    std::uint32_t code_size{};
    std::uint8_t*** code_blocks_slot{};
    const void* identity{};
};

enum class PatchError : std::uint8_t {
    Ok,
    InvalidArgument,
    DuplicateName,
    NotFound,
    Busy,
    NoMatch,
    AmbiguousMatch,
    OutOfBounds,
    Overlap,
    InvalidProgram
};

struct PatchResult {
    std::uint64_t id{};
    PatchError error{PatchError::Ok};
    explicit operator bool() const noexcept { return error == PatchError::Ok; }
};

struct PatternByte {
    std::uint8_t value{};
    bool wildcard{};
};

std::optional<std::vector<PatternByte>> parse_pattern(std::string_view text);

class PatchManager {
public:
    PatchManager();
    ~PatchManager();
    PatchManager(const PatchManager&) = delete;
    PatchManager& operator=(const PatchManager&) = delete;
    PatchResult add(std::uint32_t script_hash, std::string name, std::string_view pattern, std::int32_t offset, std::vector<std::uint8_t> replacement);
    PatchError set_enabled(std::uint64_t id, bool enabled);
    PatchError remove(std::uint64_t id);
    std::uint64_t on_vm_enter(const ProgramView& program) noexcept;
    void on_vm_leave(std::uint64_t token) noexcept;
    std::size_t patch_count() const noexcept;
    bool has_enabled_patches() const noexcept;
    bool has_enabled_patch_for(std::uint32_t script_hash) const noexcept;
    std::size_t enabled_count(std::uint32_t script_hash) const noexcept;

private:
    struct Patch;
    struct ProgramData;
    PatchError rebuild_program(std::uint32_t script_hash, ProgramData& data);
    PatchError validate_patch_set(std::uint32_t script_hash, ProgramData& data, std::vector<std::vector<std::uint8_t>>& pages);
    bool has_enabled_patch(std::uint32_t script_hash) const noexcept;

    std::vector<Patch> patches_;
    std::vector<ProgramData> programs_;
    std::uint64_t next_id_{1};
    std::uint64_t active_executions_{};
    std::thread::id active_thread_{};
    std::atomic_size_t enabled_patch_count_{};
};

PatchManager& manager() noexcept;

}
