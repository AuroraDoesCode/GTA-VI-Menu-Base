#pragma once
#include "games/gta_v_legacy/crossmap.hpp"
#include "games/gta_v_legacy/native_types.hpp"
#include "natives/invoker.hpp"
#include <algorithm>
#include <array>
#include <atomic>
#include <bitset>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <optional>
#include <span>
#include <thread>
#include <type_traits>
#include <utility>
// Legacy native invoker: crossmap-indexed handler table, call frame and typed dispatch. Header-only and free of
// Windows dependencies so that the call path is covered by portable tests.
//
// Port of the YimMenu (legacy) invoker, https://github.com/YimMenu/YimMenu/tree/master/src/invoker :
//   * the crossmap is an array of registration-table hashes in NativeIndex order            (crossmap.hpp)
//   * handlers are cached once by asking the game's own get_native_handler(table, hash)     (NativeTable::resolve)
//   * a call fills a 40-cell argument stack / 10-cell result stack and runs the handler     (CallFrame, invoke)
//   * Vector3* arguments are copied back from the context's temp vectors                    (fix_vectors)
// Deliberate differences from the reference, all of them restrictions:
//   * Calls are refused outside an explicit Scope opened on the owning thread; the reference calls freely.
//   * The handler runs behind an injectable guard (the provider installs an SEH guard); a fault is sticky.
//   * Vector write-back is done here with the same checks as the Enhanced invoker rather than by calling the
//     game's fix_vectors (the "FV" signature), and only into vectors the caller passed in.
//   * Doubles, aggregates and more than 40 arguments are rejected instead of being truncated.
namespace aurora::legacy {
// ABI header handed to the game's native handlers. Layout inferred from the reference's fix_vectors signature
// (count at +0x18, target pointers at +0x20, 16-byte temp vectors at +0x40). Unverified on a live build.
struct ScriptCallContext {
    void* result;                           // 0x00
    std::uint32_t arg_count;                // 0x08
    std::uint32_t pad0;                     // 0x0C
    std::uint64_t* args;                    // 0x10
    std::int32_t vector_count;              // 0x18
    std::uint32_t pad1;                     // 0x1C
    ScrVector* vector_targets[4];           // 0x20
    alignas(16) float vector_sources[4][4]; // 0x40: x, y, z, padding
};
static_assert(sizeof(ScriptCallContext) == 0x80 && offsetof(ScriptCallContext, args) == 0x10 &&
              offsetof(ScriptCallContext, vector_count) == 0x18 &&
              offsetof(ScriptCallContext, vector_targets) == 0x20 &&
              offsetof(ScriptCallContext, vector_sources) == 0x40);
using NativeFn = void (*)(ScriptCallContext*);
// Executes one handler. The provider installs a guarded implementation; false means the call faulted.
using Dispatch = bool (*)(NativeFn, ScriptCallContext*) noexcept;
// The game's scrNativeRegistrationTable::get_native_handler bound to its table: registration hash -> handler
// address, or 0 when the hash is not registered. The provider installs a guarded implementation.
using Resolver = std::uint64_t (*)(std::uint64_t) noexcept;
template <class T>
inline constexpr bool script_arg = (std::is_arithmetic_v<T> && !std::is_floating_point_v<T> &&
                                    sizeof(T) <= 8) ||
                                   std::is_same_v<T, float> || std::is_enum_v<T> || std::is_pointer_v<T> ||
                                   std::is_null_pointer_v<T>;
// Owns the argument and result storage for exactly one native call.
class CallFrame {
    ScriptCallContext ctx_{};
    alignas(16) std::array<std::uint64_t, 40> args_{};
    alignas(16) std::array<std::uint64_t, 10> result_{};
    std::array<const ScrVector*, 4> vector_args_{};
    std::size_t vector_arg_count_ = 0;
    bool valid_ = true;

  public:
    static constexpr std::size_t max_args = 40;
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
    // Scalars occupy one zero-extended slot. Raw doubles are rejected: script floats are 32-bit.
    template <class T> bool push(T value) noexcept {
        static_assert(script_arg<T>, "Unsupported native argument type (doubles and aggregates are rejected)");
        std::uint64_t cell = 0;
        if constexpr (std::is_null_pointer_v<T>) {
            cell = 0;
        } else if constexpr (std::is_pointer_v<T>) {
            cell = reinterpret_cast<std::uintptr_t>(value);
            // Remember caller-supplied vectors: only these may receive a write-back.
            if constexpr (std::is_same_v<std::remove_cv_t<std::remove_pointer_t<T>>, ScrVector>) {
                if (value) {
                    if (vector_arg_count_ >= vector_args_.size()) {
                        valid_ = false;
                        return false;
                    }
                    vector_args_[vector_arg_count_++] = value;
                }
            }
        } else if constexpr (std::is_same_v<T, bool>) {
            cell = value ? 1 : 0;
        } else {
            std::memcpy(&cell, &value, sizeof(T));
        }
        return push_raw(cell);
    }
    bool valid() const noexcept { return valid_; }
    ScriptCallContext* context() noexcept { return &ctx_; }
    template <class T> T result() const noexcept {
        static_assert(std::is_trivially_copyable_v<T> && sizeof(T) <= sizeof(result_));
        T value{};
        std::memcpy(static_cast<void*>(&value), result_.data(), sizeof(T));
        return value;
    }
    const std::array<std::uint64_t, 10>& cells() const noexcept { return result_; }
    // Copy vector results to the caller's vectors. Targets must be vectors that were passed in; nothing is
    // written unless every reported target is acceptable.
    native::Error fix_vectors() noexcept {
        const auto count = ctx_.vector_count;
        ctx_.vector_count = 0;
        if (count < 0 || count > 4)
            return native::Error::backend_fault;
        for (int i = 0; i < count; ++i) {
            const auto* target = ctx_.vector_targets[i];
            if (!target || std::find(vector_args_.begin(), vector_args_.begin() + vector_arg_count_, target) ==
                               vector_args_.begin() + vector_arg_count_)
                return native::Error::backend_fault;
        }
        for (int i = 0; i < count; ++i) {
            ctx_.vector_targets[i]->x = ctx_.vector_sources[i][0];
            ctx_.vector_targets[i]->y = ctx_.vector_sources[i][1];
            ctx_.vector_targets[i]->z = ctx_.vector_sources[i][2];
        }
        return native::Error::ok;
    }
};
// Binary search of the generated, strictly ascending original-hash table. Returns native_total when absent.
constexpr std::size_t lookup_position(std::uint64_t original) noexcept {
    std::size_t low = 0, high = native_lookup.size();
    while (low < high) {
        const auto mid = low + (high - low) / 2;
        if (native_lookup[mid].original < original)
            low = mid + 1;
        else
            high = mid;
    }
    return low < native_lookup.size() && native_lookup[low].original == original ? low : native_total;
}
// Crossmap index (NativeIndex value) of an original (first-seen) hash.
constexpr std::optional<std::uint32_t> native_index(std::uint64_t original) noexcept {
    const auto position = lookup_position(original);
    if (position == native_total)
        return {};
    return native_lookup[position].index;
}
struct TableSummary {
    std::size_t total = 0, usable = 0, rejected = 0, shared = 0;
};
// Full-size handler table. resolve() asks the game for each crossmap hash (the reference's cache_handlers),
// classify() records which handlers are acceptable. Only the provider may touch it.
class NativeTable {
    static inline std::array<std::uint64_t, native_total> entries_{};
    static inline std::array<std::uint64_t, native_total> scratch_{};
    static inline std::bitset<native_total> usable_{};

  public:
    static constexpr std::size_t size() noexcept { return native_total; }
    // Fills every entry with the handler address the game reports for its crossmap hash (0 when unregistered)
    // and clears the usable set. Returns the number of non-zero entries.
    static std::size_t resolve(Resolver resolver) noexcept {
        usable_.reset();
        std::size_t found = 0;
        for (std::size_t i = 0; i < native_total; ++i) {
            entries_[i] = resolver ? resolver(crossmap[i]) : 0;
            found += entries_[i] != 0;
        }
        return found;
    }
    static std::uint64_t* data() noexcept { return entries_.data(); }
    static std::uint64_t entry(std::size_t index) noexcept { return index < native_total ? entries_[index] : 0; }
    // Several natives legitimately share one implementation, so `shared` is diagnostic only. Callers that
    // need uniqueness (the provider's allowlist) must check it separately.
    template <class Valid> static TableSummary classify(Valid valid) noexcept {
        TableSummary out;
        out.total = native_total;
        usable_.reset();
        std::size_t kept = 0;
        for (std::size_t i = 0; i < native_total; ++i) {
            if (!valid(entries_[i])) {
                ++out.rejected;
                continue;
            }
            usable_.set(i);
            scratch_[kept++] = entries_[i];
        }
        std::sort(scratch_.begin(), scratch_.begin() + kept);
        out.usable = kept;
        out.shared = kept - static_cast<std::size_t>(std::unique(scratch_.begin(), scratch_.begin() + kept) -
                                                     scratch_.begin());
        return out;
    }
    static bool usable(std::size_t index) noexcept { return index < native_total && usable_.test(index); }
    static std::size_t usable_count() noexcept { return usable_.count(); }
};
class NativeInvoker {
    static bool direct_dispatch(NativeFn fn, ScriptCallContext* ctx) noexcept {
        fn(ctx);
        return true;
    }
    static inline Dispatch dispatch_ = &direct_dispatch;
    static inline std::atomic<std::thread::id> owner_{};
    static inline std::atomic<bool> fault_{false};
    static inline std::atomic<native::Error> last_error_{native::Error::ok};
    static inline bool busy_ = false;
    static native::Error finish(native::Error error) noexcept {
        last_error_.store(error, std::memory_order_relaxed);
        return error;
    }
    // Gate, dispatch and fault bookkeeping shared by the typed and the raw-cell paths.
    static native::Error run(std::size_t index, CallFrame& frame) noexcept {
        if (!frame.valid())
            return finish(native::Error::argument_overflow);
        const auto owner = owner_.load(std::memory_order_acquire);
        if (owner == std::thread::id{})
            return finish(native::Error::disabled);
        if (owner != std::this_thread::get_id())
            return finish(native::Error::wrong_thread);
        if (busy_)
            return finish(native::Error::reentrant);
        if (!NativeTable::usable(index))
            return finish(native::Error::unknown_hash);
        busy_ = true;
        const bool ok = dispatch_(reinterpret_cast<NativeFn>(NativeTable::entry(index)), frame.context());
        busy_ = false;
        if (!ok) {
            fault_.store(true, std::memory_order_release);
            return finish(native::Error::backend_fault);
        }
        return finish(native::Error::ok);
    }

  public:
    // Opens the call window on the current thread for the lifetime of the object. Native calls made outside a
    // window, from another thread or from within a running native are refused without dispatch.
    class Scope {
        bool owns_;

      public:
        Scope() noexcept {
            std::thread::id none{};
            owns_ = owner_.compare_exchange_strong(none, std::this_thread::get_id(), std::memory_order_acq_rel);
        }
        ~Scope() {
            if (owns_) {
                busy_ = false;
                owner_.store(std::thread::id{}, std::memory_order_release);
            }
        }
        Scope(const Scope&) = delete;
        Scope& operator=(const Scope&) = delete;
        bool active() const noexcept { return owns_; }
    };
    static void set_dispatch(Dispatch dispatch) noexcept { dispatch_ = dispatch ? dispatch : &direct_dispatch; }
    // Sticky: set when a handler faults or reports an unsupported vector result.
    static bool faulted() noexcept { return fault_.load(std::memory_order_acquire); }
    static native::Error last_error() noexcept { return last_error_.load(std::memory_order_relaxed); }
    static void reset_fault() noexcept { fault_.store(false, std::memory_order_release); }
    template <int Index, class Ret, bool FixVectors, class... Args>
    static native::Result<Ret> call(Args&&... args) noexcept {
        static_assert(Index >= 0 && static_cast<std::size_t>(Index) < native_total);
        static_assert(sizeof...(Args) <= CallFrame::max_args, "Too many native arguments");
        native::Result<Ret> out;
        CallFrame frame;
        (frame.push(std::forward<Args>(args)), ...);
        out.error = run(static_cast<std::size_t>(Index), frame);
        if (out.error != native::Error::ok)
            return out;
        if constexpr (FixVectors) {
            out.error = frame.fix_vectors();
        } else if (frame.context()->vector_count != 0) {
            out.error = native::Error::backend_fault;
        }
        if (out.error != native::Error::ok) {
            fault_.store(true, std::memory_order_release);
            finish(out.error);
            return out;
        }
        if constexpr (!std::is_void_v<Ret>)
            out.value = frame.template result<Ret>();
        return out;
    }
    // Typed entry point used by the generated wrappers. A refused or faulted call yields a value-initialized
    // result; callers that must distinguish it check last_error() or faulted().
    template <int Index, class Ret, bool FixVectors, class... Args> static Ret invoke(Args&&... args) noexcept {
        auto result = call<Index, Ret, FixVectors>(std::forward<Args>(args)...);
        if constexpr (!std::is_void_v<Ret>)
            return result.value;
    }
    // Cell-based path for allowlisted callers. Any vector reference is unsupported here and faults.
    static native::Error call_cells(std::size_t index, std::span<const std::uint64_t> args,
                                    std::span<std::uint64_t> result) noexcept {
        CallFrame frame;
        for (const auto cell : args)
            frame.push_raw(cell);
        auto error = run(index, frame);
        if (error == native::Error::ok && frame.context()->vector_count != 0) {
            fault_.store(true, std::memory_order_release);
            error = finish(native::Error::backend_fault);
        }
        if (error == native::Error::ok)
            std::copy_n(frame.cells().begin(), std::min(result.size(), frame.cells().size()), result.begin());
        return error;
    }
};
} // namespace aurora::legacy
