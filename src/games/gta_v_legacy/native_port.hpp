#pragma once
#include "games/gta_v_enhanced/backend.hpp"
#include "games/gta_v_legacy/native_map.hpp"
#include "games/gta_v_legacy/native_invoker.hpp"
#include <array>
#include <atomic>
#include <cstdint>
#include <initializer_list>
#include <optional>
#include <span>

namespace aurora::legacy {
// Adapts Aurora's common GTA V gameplay contract to the Legacy crossmap/invoker.
// Only hashes present in native_map.hpp can pass through this port.
class NativePort final : public enhanced::NativePort {
    std::atomic_bool& poisoned_;

  public:
    explicit NativePort(std::atomic_bool& poisoned) noexcept : poisoned_(poisoned) {}

    std::uint64_t registered_count() const noexcept override {
        return poisoned_.load(std::memory_order_acquire) ? 0 : NativeTable::usable_count();
    }

    std::optional<enhanced::Cells> invoke(std::uint64_t original_hash,
                                          std::initializer_list<std::uint64_t> args,
                                          unsigned result_cells = 1) noexcept override {
        if (poisoned_.load(std::memory_order_acquire) || args.size() > 16 || result_cells < 1 || result_cells > 3)
            return {};
        const auto index = allowed_native(original_hash);
        if (!index || !NativeTable::usable(*index))
            return {};

        std::array<std::uint64_t, 3> result{};
        const auto error = NativeInvoker::call_cells(
            *index, std::span<const std::uint64_t>(args.begin(), args.size()),
            std::span<std::uint64_t>(result.data(), result_cells));
        if (error == native::Error::backend_fault) {
            poisoned_.store(true, std::memory_order_release);
            return {};
        }
        if (error != native::Error::ok)
            return {};
        return enhanced::Cells{result[0], result[1], result[2]};
    }
};
} // namespace aurora::legacy
