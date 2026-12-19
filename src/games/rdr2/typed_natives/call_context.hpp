#pragma once












#include "games/rdr2/typed_natives/native_types.hpp"
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <type_traits>

namespace aurora::rdr2::typed {

struct CallContext {
    void* result = nullptr;
    std::uint32_t arg_count = 0;
    std::uint32_t pad0 = 0;
    std::uint64_t* args = nullptr;
    std::int32_t data_count = 0;
    std::uint32_t data[48]{};
};
static_assert(offsetof(CallContext, result) == 0x00 && offsetof(CallContext, arg_count) == 0x08 &&
              offsetof(CallContext, args) == 0x10 && offsetof(CallContext, data_count) == 0x18 &&
              offsetof(CallContext, data) == 0x1C && sizeof(CallContext) == 0xE0 && sizeof(void*) == 8);

using NativeHandler = void (*)(CallContext*);

template <class T>
inline constexpr bool script_arg = (std::is_integral_v<T> && sizeof(T) <= 8) || std::is_same_v<T, float> ||
                                   std::is_enum_v<T> || std::is_pointer_v<T> || std::is_null_pointer_v<T>;

class CallFrame {
  public:
    static constexpr std::size_t max_args = 40;
    static constexpr std::size_t result_cells = 10;

  private:
    CallContext ctx_{};
    alignas(16) std::array<std::uint64_t, max_args> args_{};
    alignas(16) std::array<std::uint64_t, result_cells> result_{};
    bool valid_ = true;

  public:
    CallFrame() noexcept {
        ctx_.result = result_.data();
        ctx_.args = args_.data();
    }
    CallFrame(const CallFrame&) = delete;
    CallFrame& operator=(const CallFrame&) = delete;

    bool push_raw(std::uint64_t cell) noexcept {
        if (!valid_ || ctx_.arg_count >= args_.size()) {
            valid_ = false;
            return false;
        }
        args_[ctx_.arg_count++] = cell;
        return true;
    }
    template <class T> bool push(T value) noexcept {
        static_assert(script_arg<T>, "Unsupported native argument type (doubles and aggregates are rejected)");
        std::uint64_t cell = 0;
        if constexpr (std::is_null_pointer_v<T>) {
            cell = 0;
        } else if constexpr (std::is_pointer_v<T>) {
            cell = static_cast<std::uint64_t>(reinterpret_cast<std::uintptr_t>(value));
        } else if constexpr (std::is_same_v<T, bool>) {
            cell = value ? 1 : 0;
        } else {
            std::memcpy(&cell, &value, sizeof(T));
        }
        return push_raw(cell);
    }
    bool valid() const noexcept { return valid_; }
    CallContext* context() noexcept { return &ctx_; }
    template <class T> T result() const noexcept {
        static_assert(std::is_trivially_copyable_v<T> && sizeof(T) <= sizeof(std::uint64_t) * result_cells);
        T value{};
        std::memcpy(static_cast<void*>(&value), result_.data(), sizeof(T));
        return value;
    }
    const std::array<std::uint64_t, result_cells>& cells() const noexcept { return result_; }
};
}
