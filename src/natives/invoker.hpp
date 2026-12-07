#pragma once
#include "context.hpp"
#include <functional>
#include <mutex>
#include <deque>
#include <thread>
namespace aurora::native {
enum class Error { ok, disabled, wrong_thread, argument_overflow, unknown_hash, backend_fault, reentrant };
template <class T> struct Result {
    Error error = Error::disabled;
    T value{};
    explicit operator bool() const noexcept {
        return error == Error::ok;
    }
};
template <> struct Result<void> {
    Error error = Error::disabled;
    explicit operator bool() const noexcept {
        return error == Error::ok;
    }
};
// An injected, verified backend must enforce native signature and execution-context
// rules. No raw handler pointer is ever invoked by this layer.
using Backend = Error (*)(void*, Hash, Context&) noexcept;
class Invoker {
    Backend backend_;
    void* userdata_;
    std::uint32_t tail_;
    std::thread::id owner_;
    bool busy_ = false;

  public:
    Invoker(Backend b, void* u, std::uint32_t verified_tail) noexcept
        : backend_(b), userdata_(u), tail_(verified_tail), owner_(std::this_thread::get_id()) {}
    Invoker(const Invoker&) = delete;
    Invoker& operator=(const Invoker&) = delete;
    bool on_owner() const noexcept {
        return std::this_thread::get_id() == owner_;
    }
    template <class Ret, class... Args> Result<Ret> invoke(Hash h, Args... args) noexcept {
        Result<Ret> out;
        if (!on_owner()) {
            out.error = Error::wrong_thread;
            return out;
        }
        if (!backend_)
            return out;
        if (busy_) {
            out.error = Error::reentrant;
            return out;
        }
        Frame frame(tail_);
        (frame.push(args), ...);
        if (!frame.valid()) {
            out.error = Error::argument_overflow;
            return out;
        }
        busy_ = true;
        out.error = backend_(userdata_, h, frame.context());
        busy_ = false;
        if constexpr (!std::is_void_v<Ret>) {
            if (out)
                out.value = frame.result<Ret>();
        }
        return out;
    }
};
class Queue {
    std::mutex mutex_;
    std::deque<std::function<void(Invoker&)>> pending_;

  public:
    bool submit(std::function<void(Invoker&)> job) {
        std::lock_guard lock(mutex_);
        if (!job || pending_.size() >= 64)
            return false;
        pending_.push_back(std::move(job));
        return true;
    }
    // Drain only from the owner, with a strict per-tick limit; never hold the
    // queue lock across a backend call. C++ callers own their completion state.
    std::size_t drain(Invoker& invoker, std::size_t max_jobs = 4) {
        if (!invoker.on_owner())
            return 0;
        std::size_t count = 0;
        while (count < max_jobs) {
            std::function<void(Invoker&)> job;
            {
                std::lock_guard lock(mutex_);
                if (pending_.empty())
                    break;
                job = std::move(pending_.front());
                pending_.pop_front();
            }
            job(invoker);
            ++count;
        }
        return count;
    }
};
} // namespace aurora::native
