#pragma once
#include "core/native_context.hpp"
#include <functional>
#include <mutex>
#include <deque>
#include <thread>
namespace aurora::native {
enum class Error { ok, disabled, wrong_thread, argument_overflow, unknown_hash, backend_fault, reentrant };
// Stable diagnostic labels; does not change dispatch or error handling.
constexpr const char* error_name(Error error) noexcept {
    switch (error) {
    case Error::ok: return "ok";
    case Error::disabled: return "disabled";
    case Error::wrong_thread: return "wrong_thread";
    case Error::argument_overflow: return "argument_overflow";
    case Error::unknown_hash: return "unknown_hash";
    case Error::backend_fault: return "backend_fault";
    case Error::reentrant: return "reentrant";
    }
    return "unrecognised_error";
}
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
}
