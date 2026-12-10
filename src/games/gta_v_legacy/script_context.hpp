#pragma once
#include <cstdint>
#include <limits>

namespace aurora::legacy {
// GTA V Legacy (pre-Enhanced) RAGE script structures:
//   scrThread::m_Context is inline at +0x08
//   scrThreadContext::ThreadId is at +0x00 and ScriptHash at +0x04
//   scrProgram::m_NameHash is at +0x58
// Keep the offsets here, separate from the newer Enhanced scrThread layout.
inline constexpr std::uintptr_t legacy_thread_context_offset = 0x08;
inline constexpr std::uintptr_t legacy_program_name_hash_offset = 0x58;
constexpr std::uint32_t joaat(const char* text) noexcept {
    std::uint32_t hash = 0;
    while (*text) {
        hash += static_cast<unsigned char>(*text++);
        hash += hash << 10;
        hash ^= hash >> 6;
    }
    hash += hash << 3;
    hash ^= hash >> 11;
    hash += hash << 15;
    return hash;
}
inline constexpr std::uint32_t main_persistent = joaat("main_persistent");

// `read_u32` must perform a guarded read. The provider supplies ReadProcessMemory; tests use a bounded fixture.
template <class ReadU32>
bool is_main_persistent_context(std::uintptr_t program, std::uintptr_t context,
                                std::uintptr_t current_thread, ReadU32&& read_u32) noexcept {
    constexpr auto max = std::numeric_limits<std::uintptr_t>::max();
    if (!program || !context || !current_thread ||
        (program & 0x7U) != 0 || (current_thread & 0x7U) != 0 ||
        current_thread > max - legacy_thread_context_offset ||
        context > max - sizeof(std::uint32_t) ||
        program > max - legacy_program_name_hash_offset - sizeof(std::uint32_t) ||
        current_thread + legacy_thread_context_offset != context)
        return false;

    std::uint32_t program_hash = 0;
    std::uint32_t thread_id = 0;
    std::uint32_t thread_hash = 0;
    if (!read_u32(program + legacy_program_name_hash_offset, program_hash) ||
        !read_u32(context, thread_id) ||
        !read_u32(context + sizeof(std::uint32_t), thread_hash))
        return false;

    return thread_id != 0 && program_hash == main_persistent && thread_hash == program_hash;
}
} // namespace aurora::legacy
