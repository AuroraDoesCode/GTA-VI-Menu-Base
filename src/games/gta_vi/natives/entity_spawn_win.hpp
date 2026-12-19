#pragma once


#include "ped_spawn.hpp"
#include <Windows.h>
#include <intrin.h>
#include <limits>
#include <algorithm>
namespace aurora::native {
class EntitySpawn {
    static constexpr std::uint64_t vehicle_task_type = 0xB160382E3F59FF92ULL;
    bool ped_mode_ = false;
    std::uint64_t task_type() const noexcept {return ped_mode_?ped_spawn::task_type:vehicle_task_type;}
    static constexpr std::uintptr_t pin_rva = 0x381A110, unpin_rva = 0x205D410;
    std::uintptr_t image_ = 0;
    std::size_t image_size_ = 0;
    int tls_slot_ = -1;
    enum class Stage { Idle, Streaming, Pinned, Settling, Blocked } stage_ = Stage::Idle;
    struct Script {
        std::uint64_t program = 0, heap = 0;
    };
    Script owner_{};
    std::uint64_t model_ = 0, started_ = 0;
    Guid ped_{}, spawned_{};
    bool seat_ = false, warned_ = false, ground_ = true;
    unsigned ground_attempts_ = 0;
    SpawnClaim claim_ = SpawnClaim::Skipped;
    alignas(16) std::uint64_t holder_[4]{};
    static bool rd(std::uint64_t p, void* out, std::size_t n) noexcept {
        SIZE_T got = 0;
        return p >= 0x10000 && n && p <= UINT64_MAX - n &&
               ReadProcessMemory(GetCurrentProcess(), reinterpret_cast<const void*>(p), out, n, &got) &&
               got == n;
    }
    template <class T> static bool rd(std::uint64_t p, T& t) noexcept {
        return rd(p, &t, sizeof(t));
    }
    bool in_image(std::uint64_t p) const noexcept {
        return p >= image_ && p - image_ < image_size_;
    }
    bool executable(std::uint64_t p) const noexcept {
        MEMORY_BASIC_INFORMATION info{};
        if (!in_image(p) || !VirtualQuery(reinterpret_cast<const void*>(p), &info, sizeof(info)) ||
            info.State != MEM_COMMIT || (info.Protect & (PAGE_GUARD | PAGE_NOACCESS)))
            return false;
        return (info.Protect & 0xff) == PAGE_EXECUTE || (info.Protect & 0xff) == PAGE_EXECUTE_READ ||
               (info.Protect & 0xff) == PAGE_EXECUTE_READWRITE ||
               (info.Protect & 0xff) == PAGE_EXECUTE_WRITECOPY;
    }
    static std::uint64_t get_program(std::uint64_t fn, std::uint64_t ctx) noexcept {
        __try {
            return reinterpret_cast<std::uint64_t (*)(std::uint64_t)>(fn)(ctx);
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            return 0;
        }
    }
    static bool engine(std::uintptr_t fn, void* a, void* b) noexcept {
        __try {
            reinterpret_cast<void (*)(void*, void*)>(fn)(a, b);
            return true;
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            return false;
        }
    }
    Script inspect(int slot) const noexcept {
        std::uint64_t block = 0, ctx = 0, vt = 0, fn = 0, heap = 0, tab = 0;
        std::uint32_t count = 0;
        if (slot < 0 || slot >= 128 || !rd(__readgsqword(0x58) + 8ULL * slot, block) || !block ||
            !rd(block + 0x1478, ctx) || !ctx || !rd(ctx, vt) || !in_image(vt) || !rd(vt + 0x20, fn) ||
            !executable(fn) || !rd(block + 0x1470, heap) || !heap)
            return {};
        auto program = get_program(fn, ctx);
        if (!program || !rd(program + 0x144, count) || !count || count > 64 || !rd(program + 0x148, tab) ||
            !tab)
            return {};
        return {program, heap};
    }
    Script current() noexcept {
        if (tls_slot_ >= 0) {
            auto s = inspect(tls_slot_);
            if (s.program)
                return s;
        }
        for (int i = 0; i < 128; ++i) {
            auto s = inspect(i);
            if (s.program) {
                tls_slot_ = i;
                return s;
            }
        }
        return {};
    }
    static bool same_script(Script a, Script b) noexcept {
        return a.program && a.program == b.program && a.heap == b.heap;
    }
    std::uint32_t find_token(std::uint64_t program) const noexcept {
        struct Range {
            std::uint64_t module, unused;
            std::uint32_t first, end;
        };
        static_assert(sizeof(Range) == 24);
        std::uint64_t tab = 0;
        std::uint32_t count = 0, found = 0;
        std::uint64_t examined = 0;
        if (!rd(program + 0x144, count) || !count || count > 64 || !rd(program + 0x148, tab) || !tab)
            return 0;

        static std::array<std::uint8_t, 136 * 2048> bytes{};
        for (std::uint32_t i = 0; i < count; ++i) {
            Range e{};
            std::uint64_t records = 0;
            if (!rd(tab + 24ULL * i, e) || !e.module || e.end < e.first || e.end - e.first > 200000 ||
                !rd(e.module + 0x30, records) || !records)
                return 0;
            examined += e.end - e.first;
            if (examined > 250000)
                return 0;
            for (std::uint32_t first = e.first; first < e.end;) {
                auto n = (std::min)(2048u, e.end - first);
                if (!rd(records + 136ULL * (first - e.first), bytes.data(), 136ULL * n))
                    return 0;
                for (std::uint32_t k = 0; k < n; ++k) {
                    std::uint64_t hash = 0;
                    std::memcpy(&hash, bytes.data() + 136ULL * k + 0x10, 8);
                    if (hash == task_type()) {
                        if (found || first + k == 0)
                            return 0;
                        found = first + k;
                    }
                }
                first += n;
            }
        }
        return found;
    }
    bool matches_type(std::uint64_t task) const noexcept {
        std::uint64_t record = 0, hash = 0;
        return rd(task, record) && record && rd(record + 0x10, hash) && hash == task_type();
    }
    std::uint64_t resolve(Script s) const noexcept {
        const auto handle = static_cast<std::uint32_t>(holder_[0]);
        if ((handle & 0x8000000fU) != 0x80000002U)
            return 0;
        std::uint64_t slots = 0, v = 0;
        std::uint32_t stride = 0;
        if (!rd(s.heap + 0x1610, slots) || !slots || !rd(s.heap + 0x161C, stride) || stride < 8 ||
            stride > 256 || !rd(slots + ((handle >> 4) & 0xFFFFFFULL) * stride, v))
            return 0;
        if (!(v & (1ULL << 56)))
            return 0;
        return v & 0x00FFFFFFFFFFFFFFULL;
    }
    void clear() noexcept {
        stage_ = Stage::Idle;
        ped_mode_ = false;
        owner_ = {};
        model_ = 0;
        started_ = 0;
        ped_ = {};
        spawned_ = {};
        seat_ = false;
        warned_ = false;
        ground_ = true;
        ground_attempts_ = 0;
        claim_ = SpawnClaim::Skipped;
        std::memset(holder_, 0, sizeof(holder_));
    }

  public:
    enum class ResultState { Idle, Waiting, Warning, Success, Failed, Blocked };
    struct Update {
        ResultState state;
        const char* message;
        std::uint64_t model = 0;
        SpawnClaim claim = SpawnClaim::Skipped;
        Guid vehicle{};
        Guid spawned_ped{};
    };
    bool configure(std::uintptr_t base, std::size_t size) noexcept {
        image_ = base;
        image_size_ = size;
        return executable(base + pin_rva) && executable(base + unpin_rva);
    }
    bool active() const noexcept {
        return stage_ != Stage::Idle;
    }
    bool blocked() const noexcept {
        return stage_ == Stage::Blocked;
    }
    Update begin(Invoker& inv, Guid ped, VehicleAction a, std::uint64_t now) noexcept {
        if (active() || !image_ || !valid_vehicle_action(a) || (a.kind != VehicleKind::Spawn && a.kind != VehicleKind::SpawnPed))
            return {ResultState::Failed, "spawn unavailable"};
        ped_mode_=a.kind==VehicleKind::SpawnPed;
        auto s = current();
        if (!s.program || !find_token(s.program))
            return {ResultState::Failed, "creation Task type absent in current script"};
        auto valid = inv.invoke<bool>(ped_mode_?ped_spawn::required[0].hash:vh(VIsVehicle), a.model);
        if (!valid || !valid.value)
            return {ResultState::Failed, "model rejected by game type check"};
        if (!inv.invoke<void>(vh(VRequest), a.model, false))
            return {ResultState::Failed, "model streaming request failed"};
        owner_ = s;
        model_ = a.model;
        ped_ = ped;
        seat_ = a.on;
        ground_ = a.ground;
        started_ = now;
        stage_ = Stage::Streaming;
        return {ResultState::Waiting, ped_mode_?"requesting ped model":"requesting vehicle model"};
    }
    Update tick(Invoker& inv, Guid ped, const GameSnapshot& s, std::uint64_t now, bool ownership_available) noexcept {
        if (stage_ == Stage::Idle)
            return {ResultState::Idle, "idle"};
        if (stage_ == Stage::Blocked)
            return {ResultState::Blocked, "spawn quarantined; restart game"};


        if (stage_ == Stage::Settling) {
            auto model = model_;
            auto v = spawned_;
            const auto claim = claim_;
            if (!same(ped, ped_) || s.health <= 0 || now - started_ > 2000) {
                clear();
                return {ResultState::Failed,
                        "creation completed; ground placement cancelled or timed out; no automatic seating"};
            }
            auto result = settle_spawn(inv, v, model, ground_attempts_++ == 0);
            if (result == GroundResult::Invalid || result == GroundResult::Fault) {
                clear();
                return {ResultState::Failed,
                        "spawned vehicle ground placement validation failed; no automatic seating"};
            }
            if (result == GroundResult::Retry) {
                if (ground_attempts_ < 4)
                    return {ResultState::Idle, "waiting for ground"};
                clear();
                return {ResultState::Success,
                        "vehicle spawned; ground placement not confirmed after four attempts; no automatic "
                        "seating",
                        model, claim, v};
            }
            bool seat = seat_ && !s.in_vehicle;
            bool seated = seat && bool(inv.invoke<void>(vh(VSeat), ped, v, -1));
            clear();
            return {ResultState::Success,
                    seat ? (seated ? "vehicle spawned; ground placement accepted; seat request sent"
                                   : "vehicle spawned; ground placement accepted; seat request failed")
                         : "vehicle spawned; ground placement accepted",
                    model, claim, v};
        }
        auto script = current();
        if (!same_script(script, owner_)) {
            if (now - started_ > 15000 && !warned_) {
                warned_ = true;
                return {ResultState::Warning, "waiting for original script/heap; task retained"};
            }
            return {ResultState::Idle, "waiting for original script"};
        }
        if (stage_ == Stage::Streaming) {
            auto loaded = inv.invoke<bool>(vh(VLoaded), model_);
            if (!loaded || now - started_ > 10000 || !same(ped, ped_) || s.in_vehicle || s.health <= 0) {
                inv.invoke<void>(vh(VRelease), model_);
                clear();
                return {ResultState::Failed, "model load timed out, failed or player changed"};
            }
            if (!loaded.value) {
                if (!inv.invoke<void>(vh(VRequest), model_, false)) {
                    inv.invoke<void>(vh(VRelease), model_);
                    clear();
                    return {ResultState::Failed, "model request failed"};
                }
                return {ResultState::Idle, "streaming"};
            }
            auto forward = inv.invoke<Vec3>(vh(VForwardVector), ped);
            Vec3 pos{};
            auto token = find_token(script.program);
            if (!token || !forward || !(ped_mode_?ped_spawn::nearby({s.x,s.y,s.z,0},forward.value,pos):spawn_position({s.x,s.y,s.z,0},forward.value,pos))) {
                inv.invoke<void>(vh(VRelease), model_);
                clear();
                return {ResultState::Failed, "spawn position or task type invalid"};
            }


            auto task = ped_mode_?ped_spawn::create(inv,model_,pos,s.heading,token):create_vehicle(inv, model_, pos, s.heading, token);
            if (!task || !task.value || !matches_type(task.value) ||
                !engine(image_ + pin_rva, holder_, reinterpret_cast<void*>(task.value)) ||
                !(holder_[0] & 0x80000000ULL)) {
                stage_ = Stage::Blocked;
                return {ResultState::Blocked, "creation/pin failed; restart game (no retry)"};
            }
            started_ = now;
            warned_ = false;
            stage_ = Stage::Pinned;
            return {ResultState::Waiting, "creation task pinned; waiting for result"};
        }
        auto task = resolve(script);
        std::uint64_t words[8]{};
        if (!task || !matches_type(task) || !rd(task, words, sizeof(words))) {
            if (!warned_) {
                warned_ = true;
                return {ResultState::Warning, "strong handle not resolved; task retained"};
            }
            return {ResultState::Idle, "waiting for pinned task"};
        }
        if (!terminal_vehicle_task(words)) {
            if (now - started_ > 15000 && !warned_) {
                warned_ = true;
                return {ResultState::Warning, "task slow; still pinned, no second spawn"};
            }
            return {ResultState::Idle, "waiting for completion"};
        }
        Guid v{words[5], words[6]};
        auto model = model_;
        bool seat = seat_ && same(ped, ped_) && !s.in_vehicle && s.health > 0;
        if (!engine(image_ + unpin_rva, holder_, nullptr)) {
            stage_ = Stage::Blocked;
            return {ResultState::Blocked, "terminal task unpin fault; restart game"};
        }


        if(ped_mode_) {
            const bool valid=!words[4]&&!native::same(v,ped)&&!native::same(v,ped_)&&ped_spawn::verify(inv,v,model);
            const bool visible=valid&&ped_spawn::show(inv,v);
            inv.invoke<void>(vh(VRelease),model);clear();
            if(!valid)return {ResultState::Failed,"ped task completed; entity/model validation failed"};
            return {ResultState::Success,visible?"ped spawned; visibility confirmed":"ped spawned; visibility not confirmed",model,SpawnClaim::Skipped,{},v};
        }
        const auto claim = words[4] ? SpawnClaim::Invalid : claim_spawn(
            inv, v, model, ownership_available && same(ped, ped_) && s.health > 0);
        const bool valid = claim != SpawnClaim::Invalid;
        if (valid && ground_) {
            if (!inv.invoke<void>(vh(VRelease), model)) {
                clear();
                return {ResultState::Failed, "vehicle spawned; model release failed; no ground placement"};
            }
            spawned_ = v;
            claim_ = claim;
            started_ = now;
            ground_attempts_ = 0;
            stage_ = Stage::Settling;
            return {ResultState::Waiting, "vehicle spawned; model verified; settling onto ground", model, claim, v};
        }
        bool seated = false;
        if (valid && seat)
            seated = bool(inv.invoke<void>(vh(VSeat), ped, v, -1));
        inv.invoke<void>(vh(VRelease), model);
        clear();
        if (!valid)
            return {ResultState::Failed, "task completed but vehicle failed existence/model validation"};
        return {ResultState::Success,
                seat
                    ? (seated ? "vehicle spawned; seat request sent" : "vehicle spawned; seat request failed")
                    : "vehicle spawned; model verified",
                model, claim, v};
    }
};
}
