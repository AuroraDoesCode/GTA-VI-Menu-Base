#pragma once
















#include "core/native_invoker.hpp"
#include "games/rdr2/typed_natives/call_context.hpp"
#include "games/rdr2/typed_natives/crossmap.hpp"
#include <algorithm>
#include <atomic>
#include <bitset>
#include <optional>
#include <span>
#include <thread>

namespace aurora::rdr2::typed {


using GetNativeHandlerFn = NativeHandler (*)(std::int64_t hash);
using FixVectorsFn = void (*)(CallContext*);
using Dispatch = bool (*)(NativeHandler, CallContext*) noexcept;


struct Resolver {
    GetNativeHandlerFn get_handler = nullptr;
    FixVectorsFn fix_vectors = nullptr;
};


inline constexpr std::uint64_t last_registered_probe = 0xCCB4635A071FB62DULL;


inline constexpr std::int32_t max_vector_fixups = 48;

struct TableSummary {
    std::size_t total = 0, usable = 0, missing = 0;
};

constexpr std::size_t lookup_position(std::uint64_t hash) noexcept {
    std::size_t low = 0, high = native_lookup.size();
    while (low < high) {
        const auto mid = low + (high - low) / 2;
        if (native_lookup[mid].hash < hash) low = mid + 1; else high = mid;
    }
    return low < native_lookup.size() && native_lookup[low].hash == hash ? low : native_total;
}
constexpr std::optional<std::uint32_t> native_index(std::uint64_t hash) noexcept {
    const auto p = lookup_position(hash);
    if (p == native_total) return {};
    return native_lookup[p].index;
}

class NativeTable {
    static inline std::array<NativeHandler, native_total> handlers_{};
    static inline std::bitset<native_total> usable_{};
    static inline FixVectorsFn fix_vectors_ = nullptr;
    static inline std::atomic<bool> bound_{false};

  public:
    static constexpr std::size_t size() noexcept { return native_total; }

    static bool registration_complete(const Resolver& r) noexcept {
        return r.get_handler && r.get_handler(static_cast<std::int64_t>(last_registered_probe)) != nullptr;
    }

    static TableSummary bind(const Resolver& r) noexcept {
        TableSummary out;
        out.total = native_total;
        usable_.reset();
        handlers_.fill(nullptr);
        fix_vectors_ = r.fix_vectors;
        if (!r.get_handler) {
            bound_.store(false, std::memory_order_release);
            out.missing = native_total;
            return out;
        }
        for (std::size_t i = 0; i < native_total; ++i) {
            const auto h = r.get_handler(static_cast<std::int64_t>(crossmap[i]));
            if (!h) { ++out.missing; continue; }
            handlers_[i] = h;
            usable_.set(i);
            ++out.usable;
        }
        bound_.store(true, std::memory_order_release);
        return out;
    }
    static void unbind() noexcept {
        bound_.store(false, std::memory_order_release);
        usable_.reset();
        handlers_.fill(nullptr);
        fix_vectors_ = nullptr;
    }
    static bool bound() noexcept { return bound_.load(std::memory_order_acquire); }
    static bool usable(std::size_t i) noexcept { return i < native_total && usable_.test(i); }
    static std::size_t usable_count() noexcept { return usable_.count(); }
    static NativeHandler handler(std::size_t i) noexcept { return usable(i) ? handlers_[i] : nullptr; }
    static FixVectorsFn fix_vectors() noexcept { return fix_vectors_; }
};

#if defined(_MSC_VER)

inline bool guarded_dispatch(NativeHandler fn, CallContext* ctx) noexcept {
    __try { fn(ctx); return true; } __except (1) { return false; }
}
#endif

class NativeInvoker {
    static bool direct_dispatch(NativeHandler fn, CallContext* ctx) noexcept { fn(ctx); return true; }
    static inline Dispatch dispatch_ = &direct_dispatch;
    static inline std::atomic<std::thread::id> owner_{};
    static inline std::atomic<bool> fault_{false};
    static inline std::atomic<native::Error> last_error_{native::Error::ok};
    static inline bool busy_ = false;
    static native::Error finish(native::Error e) noexcept { last_error_.store(e, std::memory_order_relaxed); return e; }
    static native::Error latch(native::Error e) noexcept { fault_.store(true, std::memory_order_release); return finish(e); }

    static native::Error run(std::size_t index, CallFrame& frame) noexcept {
        if (!frame.valid()) return finish(native::Error::argument_overflow);
        const auto owner = owner_.load(std::memory_order_acquire);
        if (owner == std::thread::id{}) return finish(native::Error::disabled);
        if (owner != std::this_thread::get_id()) return finish(native::Error::wrong_thread);
        if (busy_) return finish(native::Error::reentrant);
        if (fault_.load(std::memory_order_acquire)) return finish(native::Error::backend_fault);
        if (!NativeTable::bound()) return finish(native::Error::disabled);
        const auto handler = NativeTable::handler(index);
        if (!handler) return finish(native::Error::unknown_hash);
        busy_ = true;
        const bool ok = dispatch_(handler, frame.context());
        busy_ = false;
        if (!ok) return latch(native::Error::backend_fault);
        return finish(native::Error::ok);
    }
    static native::Error settle_vectors(CallFrame& frame) noexcept {
        auto* ctx = frame.context();
        const auto count = ctx->data_count;
        if (count == 0) return native::Error::ok;
        if (count < 0 || count > max_vector_fixups || !NativeTable::fix_vectors()) {
            ctx->data_count = 0;
            return native::Error::backend_fault;
        }
        busy_ = true;
        NativeTable::fix_vectors()(ctx);
        busy_ = false;
        ctx->data_count = 0;
        return native::Error::ok;
    }

  public:

    class Scope {
        bool owns_;
      public:
        Scope() noexcept {
            std::thread::id none{};
            owns_ = owner_.compare_exchange_strong(none, std::this_thread::get_id(), std::memory_order_acq_rel);
        }
        ~Scope() {
            if (owns_) { busy_ = false; owner_.store(std::thread::id{}, std::memory_order_release); }
        }
        Scope(const Scope&) = delete;
        Scope& operator=(const Scope&) = delete;
        bool active() const noexcept { return owns_; }
    };
    static void set_dispatch(Dispatch d) noexcept { dispatch_ = d ? d : &direct_dispatch; }
    static bool faulted() noexcept { return fault_.load(std::memory_order_acquire); }
    static native::Error last_error() noexcept { return last_error_.load(std::memory_order_relaxed); }
    static void reset_fault() noexcept { fault_.store(false, std::memory_order_release); }


    static NativeHandler handler(std::size_t index) noexcept { return NativeTable::handler(index); }



    template <int Index, class Ret, bool FixVectors, class... Args>
    static native::Result<Ret> call(Args&&... args) noexcept {
        static_assert(Index >= 0 && static_cast<std::size_t>(Index) < native_total);
        static_assert(sizeof...(Args) <= CallFrame::max_args, "Too many native arguments");
        native::Result<Ret> out;
        CallFrame frame;
        (frame.push(std::forward<Args>(args)), ...);
        out.error = run(static_cast<std::size_t>(Index), frame);
        if (out.error != native::Error::ok) return out;
        if (const auto e = settle_vectors(frame); e != native::Error::ok) {
            out.error = latch(e);
            return out;
        }
        if constexpr (!std::is_void_v<Ret>) out.value = frame.template result<Ret>();
        return out;
    }
    template <int Index, class Ret, bool FixVectors, class... Args> static Ret invoke(Args&&... args) noexcept {
        auto r = call<Index, Ret, FixVectors>(std::forward<Args>(args)...);
        if constexpr (!std::is_void_v<Ret>) return r.value;
    }

    static native::Error call_cells(std::size_t index, std::span<const std::uint64_t> args,
                                    std::span<std::uint64_t> result) noexcept {
        CallFrame frame;
        for (const auto cell : args) frame.push_raw(cell);
        auto e = run(index, frame);
        if (e == native::Error::ok) {
            if (const auto v = settle_vectors(frame); v != native::Error::ok) e = latch(v);
        }
        if (e == native::Error::ok)
            std::copy_n(frame.cells().begin(), std::min(result.size(), frame.cells().size()), result.begin());
        return e;
    }
};
}
