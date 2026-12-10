#include "games/gta_v_legacy/native_port.hpp"
#include "games/gta_v_legacy/script_context.hpp"
#include <atomic>
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <limits>
#include <unordered_map>
#include <thread>

using namespace aurora;
namespace {
unsigned checks = 0;
void check(bool ok, const char* message) {
    ++checks;
    if (!ok) { std::cerr << "FAIL: " << message << '\n'; std::abort(); }
}
void player_id_handler(legacy::ScriptCallContext* context) {
    auto* result = static_cast<std::uint64_t*>(context->result);
    result[0] = 7;
}
void coords_handler(legacy::ScriptCallContext* context) {
    auto* result = static_cast<std::uint64_t*>(context->result);
    result[0] = enhanced::float_cell(11.f);
    result[1] = enhanced::float_cell(22.f);
    result[2] = enhanced::float_cell(33.f);
}

void script_context_checks() {
    const std::uintptr_t program = 0x1000;
    const std::uintptr_t thread = 0x2000;
    const std::uintptr_t context = thread + legacy::legacy_thread_context_offset;
    std::unordered_map<std::uintptr_t, std::uint32_t> memory{
        {program + legacy::legacy_program_name_hash_offset, legacy::main_persistent},
        {context, 17},
        {context + sizeof(std::uint32_t), legacy::main_persistent},
    };
    const auto reader = [&memory](std::uintptr_t address, std::uint32_t& value) noexcept {
        const auto found = memory.find(address);
        if (found == memory.end()) return false;
        value = found->second;
        return true;
    };
    check(legacy::is_main_persistent_context(program, context, thread, reader),
          "Legacy inline thread context and program hashes validate");
    check(!legacy::is_main_persistent_context(program, context, thread + 0x100, reader),
          "context cannot be borrowed from a different current thread");
    memory[context] = 0;
    check(!legacy::is_main_persistent_context(program, context, thread, reader),
          "idle script thread is rejected");
    memory[context] = 17;
    memory[context + sizeof(std::uint32_t)] ^= 1;
    check(!legacy::is_main_persistent_context(program, context, thread, reader),
          "thread/program script hash mismatch is rejected");
    memory[context + sizeof(std::uint32_t)] = legacy::main_persistent;
    memory[program + legacy::legacy_program_name_hash_offset] ^= 1;
    check(!legacy::is_main_persistent_context(program, context, thread, reader),
          "non-main_persistent program is rejected");
    check(!legacy::is_main_persistent_context(0, context, thread, reader),
          "null program pointer is rejected");
    check(!legacy::is_main_persistent_context(program, context, 0, reader),
          "null current-thread pointer is rejected");
    check(!legacy::is_main_persistent_context(std::numeric_limits<std::uintptr_t>::max() - 0x10,
                                               context, thread, reader),
          "pointer arithmetic overflow is rejected");
    check(!legacy::is_main_persistent_context(program, std::numeric_limits<std::uintptr_t>::max() - 1,
                                               thread, reader),
          "context pointer overflow is rejected");
}

}

int main() {
    script_context_checks();
    const auto index = legacy::allowed_native(enhanced::hash::player_id);
    check(index.has_value(), "PLAYER_ID exists in Legacy allowlist");
    auto* table = legacy::NativeTable::data();
    table[*index] = reinterpret_cast<std::uintptr_t>(&player_id_handler);
    const auto coords_index = legacy::allowed_native(enhanced::hash::coords);
    check(coords_index.has_value(), "GET_ENTITY_COORDS exists in Legacy allowlist");
    table[*coords_index] = reinterpret_cast<std::uintptr_t>(&coords_handler);
    const auto summary = legacy::NativeTable::classify([](std::uint64_t value) { return value != 0; });
    check(summary.usable == 2 && legacy::NativeTable::usable(*index) && legacy::NativeTable::usable(*coords_index),
          "Legacy table classifies mapped handlers");

    std::atomic_bool poisoned{false};
    legacy::NativePort port(poisoned);
    check(port.registered_count() == 2, "Legacy NativePort reports usable handler count");
    check(!port.invoke(enhanced::hash::player_id, {}), "native call refused outside explicit call scope");
    check(legacy::NativeInvoker::last_error() == native::Error::disabled, "outside-scope error is preserved");

    {
        legacy::NativeInvoker::Scope scope;
        check(scope.active(), "scope owns current thread");
        const auto result = port.invoke(enhanced::hash::player_id, {});
        check(result.has_value() && (*result)[0] == 7, "Legacy NativePort dispatches allowlisted hash through crossmap index");
        const auto vector_result = port.invoke(enhanced::hash::coords, {100, 1}, 3);
        check(vector_result && enhanced::as_float((*vector_result)[0]) == 11.f &&
              enhanced::as_float((*vector_result)[1]) == 22.f && enhanced::as_float((*vector_result)[2]) == 33.f,
              "Legacy NativePort returns all requested vector result cells");
        const auto scalar_result = port.invoke(enhanced::hash::coords, {100, 1}, 1);
        check(scalar_result && enhanced::as_float((*scalar_result)[0]) == 11.f && (*scalar_result)[1] == 0 &&
              (*scalar_result)[2] == 0, "Legacy NativePort respects requested result width");
        check(!port.invoke(0xDEADBEEF12345678ULL, {}), "unmapped native hash is refused");

        bool worker_refused = false;
        std::thread worker([&] { worker_refused = !port.invoke(enhanced::hash::player_id, {}); });
        worker.join();
        check(worker_refused, "NativePort refuses invocation from a non-owner thread");
    }
    check(!port.invoke(enhanced::hash::player_id, {}), "scope closes after callback");
    check(!poisoned.load(), "ordinary refusal does not poison provider");

    legacy::NativeInvoker::set_dispatch(nullptr);
    legacy::NativeTable::classify([](std::uint64_t) { return false; });
    std::cout << "Legacy NativePort: " << checks << " checks passed\n";
}
