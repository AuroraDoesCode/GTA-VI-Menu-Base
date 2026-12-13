#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <type_traits>
namespace aurora::native {
using Hash = std::uint64_t;
struct alignas(16) Guid {
    std::uint64_t low{}, high{};
};
struct alignas(16) Vec3 {
    float x{}, y{}, z{}, pad{};
};

struct Context {
    std::uint64_t* args;
    void* result;
    std::int32_t slots;
    std::uint32_t tail;
};
static_assert(sizeof(void*) == 8 && sizeof(Context) == 24 && offsetof(Context, slots) == 16 &&
              offsetof(Context, tail) == 20);
static_assert(sizeof(Guid) == 16 && sizeof(Vec3) == 16);
template <class T> struct NativePtr {
    T* value{};
};
template <class T> constexpr NativePtr<T> ptr(T* value) noexcept { return {value}; }
template <class T>
inline constexpr bool value_type = std::is_integral_v<T> || std::is_enum_v<T> || std::is_same_v<T, float> ||
                                   std::is_same_v<T, double> || std::is_same_v<T, Guid> || std::is_same_v<T, Vec3>;
class Frame {
    alignas(16) std::array<std::uint64_t, 32> args_{};
    alignas(16) std::array<std::uint64_t, 4> result_{};
    Context ctx_{args_.data(), result_.data(), 0, 0};
    bool valid_ = true;
    bool reserve(std::size_t count) noexcept {
        if (!valid_ || count > args_.size() - static_cast<std::size_t>(ctx_.slots)) {
            valid_ = false;
            return false;
        }
        return true;
    }

  public:
    explicit Frame(std::uint32_t tail) noexcept {
        ctx_.tail = tail;
    }
    Frame(const Frame&) = delete;
    Frame& operator=(const Frame&) = delete;
    Frame(Frame&&) = delete;
    Frame& operator=(Frame&&) = delete;
    template <class T> bool push(T value) noexcept {
        static_assert(value_type<T> && sizeof(T) <= 16, "Use a supported native value type");
        constexpr auto n = (sizeof(T) + 7) / 8;
        if (!reserve(n)) return false;
        auto* dest = &args_[ctx_.slots];
        if constexpr (std::is_same_v<T, bool>)
            *dest = value ? 1 : 0;
        else
            std::memcpy(dest, &value, sizeof(T));
        ctx_.slots += static_cast<std::int32_t>(n);
        return true;
    }
    template <class T> bool push(NativePtr<T> value) noexcept {
        static_assert(sizeof(T*) == 8, "Native pointer arguments require a 64-bit target");
        if (!reserve(1)) return false;
        args_[ctx_.slots++] = static_cast<std::uint64_t>(reinterpret_cast<std::uintptr_t>(value.value));
        return true;
    }
    bool valid() const noexcept {
        return valid_;
    }
    Context& context() noexcept {
        return ctx_;
    }
    template <class T> T result() const noexcept {
        static_assert(value_type<T> && sizeof(T) <= sizeof(result_));
        if constexpr (std::is_same_v<T, bool>)
            return (result_[0] & 0xff) != 0;
        else {
            T value{};
            std::memcpy(static_cast<void*>(&value), result_.data(), sizeof(T));
            return value;
        }
    }
};
}
