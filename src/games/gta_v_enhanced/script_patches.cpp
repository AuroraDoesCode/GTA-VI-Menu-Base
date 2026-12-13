#include "games/gta_v_enhanced/script_patches.hpp"
#include <algorithm>
#include <charconv>
#include <cstring>
#include <limits>
#include <mutex>
#include <string>
#include <thread>

namespace aurora::enhanced::script {
namespace {
constexpr std::uint32_t page_size = 0x4000;
std::mutex manager_mutex;

struct ActiveFrame {
    const void* owner{};
    std::uint64_t token{};
    std::uint8_t*** slot{};
    std::uint8_t** previous{};
};
thread_local std::vector<ActiveFrame> active_frames;

std::optional<std::size_t> find_unique(const std::vector<std::vector<std::uint8_t>>& pages, std::uint32_t code_size, const std::vector<PatternByte>& pattern, bool& ambiguous) {
    ambiguous = false;
    if (pattern.empty() || code_size < pattern.size()) return std::nullopt;
    auto byte_at = [&](std::size_t index) -> std::uint8_t {
        return pages[index / page_size][index % page_size];
    };
    std::optional<std::size_t> match;
    const auto limit = static_cast<std::size_t>(code_size) - pattern.size();
    for (std::size_t offset = 0; offset <= limit; ++offset) {
        bool matches = true;
        for (std::size_t i = 0; i < pattern.size(); ++i) {
            if (!pattern[i].wildcard && byte_at(offset + i) != pattern[i].value) {
                matches = false;
                break;
            }
        }
        if (!matches) continue;
        if (match) {
            ambiguous = true;
            return std::nullopt;
        }
        match = offset;
    }
    return match;
}

bool ranges_overlap(std::size_t a, std::size_t a_size, std::size_t b, std::size_t b_size) noexcept {
    return a < b + b_size && b < a + a_size;
}
}

struct PatchManager::Patch {
    std::uint64_t id{};
    std::uint32_t script_hash{};
    std::string name;
    std::vector<PatternByte> pattern;
    std::int32_t offset{};
    std::vector<std::uint8_t> replacement;
    bool enabled{};
};

struct PatchManager::ProgramData {
    std::uint32_t script_hash{};
    std::uint32_t code_size{};
    std::uint8_t** source_blocks{};
    const void* identity{};
    std::vector<std::vector<std::uint8_t>> source_pages;
    std::vector<std::vector<std::uint8_t>> pages;
    std::vector<std::uint8_t*> page_ptrs;
};

PatchManager::PatchManager() = default;
PatchManager::~PatchManager() = default;

std::optional<std::vector<PatternByte>> parse_pattern(std::string_view text) {
    std::vector<PatternByte> result;
    std::size_t cursor = 0;
    while (cursor < text.size()) {
        while (cursor < text.size() && (text[cursor] == ' ' || text[cursor] == '\t' || text[cursor] == '\r' || text[cursor] == '\n')) ++cursor;
        if (cursor == text.size()) break;
        const auto begin = cursor;
        while (cursor < text.size() && text[cursor] != ' ' && text[cursor] != '\t' && text[cursor] != '\r' && text[cursor] != '\n') ++cursor;
        const auto token = text.substr(begin, cursor - begin);
        if (token == "?" || token == "??") {
            result.push_back({0, true});
            continue;
        }
        if (token.size() != 2) return std::nullopt;
        unsigned value = 0;
        const auto parsed = std::from_chars(token.data(), token.data() + token.size(), value, 16);
        if (parsed.ec != std::errc{} || parsed.ptr != token.data() + token.size() || value > 0xff) return std::nullopt;
        result.push_back({static_cast<std::uint8_t>(value), false});
    }
    if (result.empty()) return std::nullopt;
    return result;
}

PatchResult PatchManager::add(std::uint32_t script_hash, std::string name, std::string_view pattern, std::int32_t offset, std::vector<std::uint8_t> replacement) {
    if (!script_hash || name.empty() || name.size() > 64 || pattern.empty() || pattern.size() > 1024 || replacement.empty() || replacement.size() > 256) return {0, PatchError::InvalidArgument};
    auto parsed = parse_pattern(pattern);
    if (!parsed) return {0, PatchError::InvalidArgument};
    std::lock_guard lock(manager_mutex);
    if (active_executions_) return {0, PatchError::Busy};
    if (std::any_of(patches_.begin(), patches_.end(), [&](const Patch& patch) { return patch.script_hash == script_hash && patch.name == name; })) return {0, PatchError::DuplicateName};
    const auto id = next_id_++;
    patches_.push_back({id, script_hash, std::move(name), std::move(*parsed), offset, std::move(replacement), false});
    return {id, PatchError::Ok};
}

PatchError PatchManager::rebuild_program(std::uint32_t script_hash, ProgramData& data) {
    if (!data.source_blocks || !data.code_size || data.pages.empty()) return PatchError::InvalidProgram;
    auto pages = data.source_pages;
    auto error = validate_patch_set(script_hash, data, pages);
    if (error != PatchError::Ok) return error;
    data.pages = std::move(pages);
    data.page_ptrs.resize(data.pages.size());
    for (std::size_t i = 0; i < data.pages.size(); ++i) data.page_ptrs[i] = data.pages[i].data();
    return PatchError::Ok;
}

PatchError PatchManager::validate_patch_set(std::uint32_t script_hash, ProgramData& data, std::vector<std::vector<std::uint8_t>>& pages) {
    std::vector<std::pair<std::size_t, std::size_t>> occupied;
    for (const auto& patch : patches_) {
        if (patch.script_hash != script_hash || !patch.enabled) continue;
        bool ambiguous = false;
        auto match = find_unique(data.source_pages, data.code_size, patch.pattern, ambiguous);
        if (!match) return ambiguous ? PatchError::AmbiguousMatch : PatchError::NoMatch;
        const auto target_signed = static_cast<std::int64_t>(*match) + patch.offset;
        if (target_signed < 0 || static_cast<std::uint64_t>(target_signed) > data.code_size || patch.replacement.size() > data.code_size - static_cast<std::uint32_t>(target_signed)) return PatchError::OutOfBounds;
        const auto target = static_cast<std::size_t>(target_signed);
        for (const auto& range : occupied) if (ranges_overlap(target, patch.replacement.size(), range.first, range.second)) return PatchError::Overlap;
        occupied.emplace_back(target, patch.replacement.size());
        for (std::size_t i = 0; i < patch.replacement.size(); ++i) pages[(target + i) / page_size][(target + i) % page_size] = patch.replacement[i];
    }
    return PatchError::Ok;
}

PatchError PatchManager::set_enabled(std::uint64_t id, bool enabled) {
    std::lock_guard lock(manager_mutex);
    if (active_executions_) return PatchError::Busy;
    auto patch = std::find_if(patches_.begin(), patches_.end(), [&](const Patch& item) { return item.id == id; });
    if (patch == patches_.end()) return PatchError::NotFound;
    if (patch->enabled == enabled) return PatchError::Ok;
    patch->enabled = enabled;
    auto data = std::find_if(programs_.begin(), programs_.end(), [&](const ProgramData& item) { return item.script_hash == patch->script_hash; });
    if (data != programs_.end()) {
        const auto rebuilt = rebuild_program(patch->script_hash, *data);
        if (rebuilt != PatchError::Ok) {
            patch->enabled = !enabled;
            rebuild_program(patch->script_hash, *data);
            return rebuilt;
        }
    }
    if (enabled) enabled_patch_count_.fetch_add(1, std::memory_order_release);
    else enabled_patch_count_.fetch_sub(1, std::memory_order_release);
    return PatchError::Ok;
}

PatchError PatchManager::remove(std::uint64_t id) {
    std::lock_guard lock(manager_mutex);
    if (active_executions_) return PatchError::Busy;
    auto patch = std::find_if(patches_.begin(), patches_.end(), [&](const Patch& item) { return item.id == id; });
    if (patch == patches_.end()) return PatchError::NotFound;
    const auto script_hash = patch->script_hash;
    const auto index = static_cast<std::size_t>(std::distance(patches_.begin(), patch));
    const auto removed = *patch;
    patches_.erase(patch);
    auto data = std::find_if(programs_.begin(), programs_.end(), [&](const ProgramData& item) { return item.script_hash == script_hash; });
    if (data != programs_.end()) {
        const auto rebuilt = rebuild_program(script_hash, *data);
        if (rebuilt != PatchError::Ok) {
            patches_.insert(patches_.begin() + static_cast<std::ptrdiff_t>(index), removed);
            return rebuilt;
        }
    }
    if (removed.enabled) enabled_patch_count_.fetch_sub(1, std::memory_order_release);
    return PatchError::Ok;
}

bool PatchManager::has_enabled_patch(std::uint32_t script_hash) const noexcept {
    return std::any_of(patches_.begin(), patches_.end(), [&](const Patch& patch) { return patch.script_hash == script_hash && patch.enabled; });
}

std::uint64_t PatchManager::on_vm_enter(const ProgramView& program) noexcept {
    try {
    if (!program.script_hash || !program.code_size || program.code_size > 0x200000 || !program.code_blocks_slot || !program.identity) return 0;
    std::lock_guard lock(manager_mutex);
    if (!has_enabled_patch(program.script_hash)) return 0;
    const auto thread = std::this_thread::get_id();
    if (active_executions_ && active_thread_ != thread) return 0;
    auto** current_blocks = *program.code_blocks_slot;
    if (!current_blocks) return 0;
    auto data = std::find_if(programs_.begin(), programs_.end(), [&](const ProgramData& item) { return item.script_hash == program.script_hash; });
    bool source_changed = false;
    if (data != programs_.end() && current_blocks == data->source_blocks && data->source_pages.size() == (program.code_size + page_size - 1) / page_size) {
        for (std::size_t i = 0; i < data->source_pages.size(); ++i) {
            if (!current_blocks[i] || std::memcmp(current_blocks[i], data->source_pages[i].data(), data->source_pages[i].size()) != 0) {
                source_changed = true;
                break;
            }
        }
    }
    const bool refresh = data == programs_.end() || data->identity != program.identity || data->code_size != program.code_size || source_changed || (current_blocks != data->source_blocks && current_blocks != data->page_ptrs.data());
    if (refresh && data != programs_.end() && active_executions_) return 0;
    if (refresh) {
        ProgramData fresh;
        fresh.script_hash = program.script_hash;
        fresh.code_size = program.code_size;
        fresh.source_blocks = current_blocks;
        fresh.identity = program.identity;
        const auto page_count = (program.code_size + page_size - 1) / page_size;
        fresh.source_pages.resize(page_count);
        fresh.pages.resize(page_count);
        fresh.page_ptrs.resize(page_count);
        for (std::uint32_t i = 0; i < page_count; ++i) {
            const auto size = std::min<std::uint32_t>(page_size, program.code_size - i * page_size);
            if (!current_blocks[i]) return 0;
            fresh.source_pages[i].assign(current_blocks[i], current_blocks[i] + size);
            fresh.pages[i] = fresh.source_pages[i];
        }
        for (std::size_t i = 0; i < fresh.pages.size(); ++i) fresh.page_ptrs[i] = fresh.pages[i].data();
        auto rebuilt = rebuild_program(program.script_hash, fresh);
        if (rebuilt != PatchError::Ok) return 0;
        if (data == programs_.end()) {
            programs_.push_back(std::move(fresh));
            data = std::prev(programs_.end());
        } else {
            *data = std::move(fresh);
        }
    }
    const auto token = next_id_++;
    active_frames.push_back({this, token, program.code_blocks_slot, current_blocks});
    if (current_blocks != data->page_ptrs.data()) *program.code_blocks_slot = data->page_ptrs.data();
    if (!active_executions_) active_thread_ = thread;
    ++active_executions_;
    return token;
    } catch (...) {
        return 0;
    }
}
void PatchManager::on_vm_leave(std::uint64_t token) noexcept {
    if (!token || active_frames.empty() || active_frames.back().owner != this || active_frames.back().token != token) return;
    const auto frame = active_frames.back();
    active_frames.pop_back();
    if (frame.slot) *frame.slot = frame.previous;
    std::lock_guard lock(manager_mutex);
    if (active_executions_) --active_executions_;
    if (!active_executions_) active_thread_ = {};
}

bool PatchManager::has_enabled_patches() const noexcept {
    return enabled_patch_count_.load(std::memory_order_acquire) != 0;
}

bool PatchManager::has_enabled_patch_for(std::uint32_t script_hash) const noexcept {
    std::lock_guard lock(manager_mutex);
    return has_enabled_patch(script_hash);
}

std::size_t PatchManager::patch_count() const noexcept {
    std::lock_guard lock(manager_mutex);
    return patches_.size();
}

std::size_t PatchManager::enabled_count(std::uint32_t script_hash) const noexcept {
    std::lock_guard lock(manager_mutex);
    return static_cast<std::size_t>(std::count_if(patches_.begin(), patches_.end(), [&](const Patch& patch) { return patch.script_hash == script_hash && patch.enabled; }));
}

PatchManager& manager() noexcept {
    static PatchManager instance;
    return instance;
}

}
