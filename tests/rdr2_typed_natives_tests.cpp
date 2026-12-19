
#include "games/rdr2/typed_natives/natives.hpp"
#include <bit>
#include <cstdlib>
#include <iostream>
#include <bitset>
#include <thread>
#include <unordered_map>
#include <unordered_set>
using namespace aurora::rdr2::typed;
using aurora::native::Error;
#if __has_include(<script/scrNativeHandler.hpp>)

#include <script/scrNativeHandler.hpp>
namespace {
struct Probe : rage::scrNativeCallContext {
    std::uint64_t ret[2]{}, argv[2]{};
    Probe() { m_ReturnValue = ret; m_Args = argv; m_DataCount = 3; m_Data[0] = 0xAABBCCDDu; m_Data[47] = 0x11223344u; }
};
static_assert(sizeof(rage::scrNativeCallContext) == sizeof(aurora::rdr2::typed::CallContext));
static_assert(std::is_same_v<rage::scrNativeHandler, void (*)(rage::scrNativeCallContext*)>);
static_assert(sizeof(rage::scrNativeHash) == sizeof(std::int64_t));
void layout_cross_check() {
    Probe p; p.PushArg(5); p.PushArg(2.5f);
    const auto* c = reinterpret_cast<const aurora::rdr2::typed::CallContext*>(static_cast<rage::scrNativeCallContext*>(&p));
    if (c->result != p.ret || c->args != p.argv || c->arg_count != 2 || c->data_count != 3 || c->data[0] != 0xAABBCCDDu || c->data[47] != 0x11223344u) { std::cerr << "FAIL: CallContext layout differs from RDR-Classes\n"; std::exit(1); }
}
}
#define HAVE_RDR_CLASSES 1
#endif
namespace {
void check(bool ok, const char* msg) { if (!ok) { std::cerr << "FAIL: " << msg << '\n'; std::exit(1); } }
constexpr std::size_t idx(NativeIndex i) { return static_cast<std::size_t>(i); }

int calls = 0, fix_calls = 0, mode = 0;
std::uint64_t seen[8]{};
std::uint32_t seen_count = 0;
void record(CallContext* c) { ++calls; seen_count = c->arg_count; for (std::uint32_t i = 0; i < c->arg_count && i < 8; ++i) seen[i] = c->args[i]; }
template <class T> void put(CallContext* c, T v) { std::memcpy(c->result, &v, sizeof(v)); }
float as_f(std::uint64_t v) { return std::bit_cast<float>(static_cast<std::uint32_t>(v)); }

void h_record(CallContext* c) { record(c); }
void h_int7(CallContext* c) { record(c); put<std::int32_t>(c, 7); }
void h_float(CallContext* c) { record(c); put<float>(c, 2.5f); }
void h_vec(CallContext* c) { record(c); auto* r = static_cast<std::uint64_t*>(c->result); const float v[3]{1.5f, -2.5f, 3.5f}; for (int i = 0; i < 3; ++i) { r[i] = 0; std::memcpy(&r[i], &v[i], 4); } }
void h_vector_arg(CallContext* c) { record(c); c->data_count = mode == 1 ? max_vector_fixups + 1 : mode == 2 ? -1 : 1; }
void h_nested(CallContext* c) { record(c); (void)natives::BUILTIN::TIMERA(); put<std::int32_t>(c, static_cast<std::int32_t>(NativeInvoker::last_error())); }
void h_dirty_result(CallContext* c) { record(c); }

void fix(CallContext* c) { ++fix_calls; check(c->data_count >= 1, "FixVectors only sees a validated, non-zero count"); }
bool failing(NativeHandler, CallContext*) noexcept { return false; }

std::unordered_map<std::uint64_t, NativeHandler> installed;
void install(NativeIndex i, NativeHandler h) { installed[crossmap[idx(i)]] = h; }
NativeHandler resolve(std::int64_t hash_signed) {
    const auto hash = static_cast<std::uint64_t>(hash_signed);
    if (hash == last_registered_probe) return &h_record;
    const auto it = installed.find(hash);
    return it == installed.end() ? nullptr : it->second;
}
Resolver good{&resolve, &fix};
void reset() {
    NativeTable::unbind(); NativeTable::bind(good);
    calls = fix_calls = mode = 0; seen_count = 0; NativeInvoker::reset_fault(); NativeInvoker::set_dispatch(nullptr);
}
}

int main() {
    static_assert(native_total == 7130 && sizeof(CallContext) == 0xE0 && offsetof(CallContext, data_count) == 0x18);
#ifdef HAVE_RDR_CLASSES
    layout_cross_check();
#endif

    std::unordered_set<std::uint64_t> hashes(crossmap.begin(), crossmap.end());
    check(hashes.size() == native_total, "hashes unique");
    std::bitset<native_total> seen_idx;
    for (std::size_t i = 0; i < native_total; ++i) {
        const auto& row = native_lookup[i];
        if (i) check(native_lookup[i - 1].hash < row.hash, "lookup strictly ascending");
        check(row.index < native_total && !seen_idx.test(row.index) && crossmap[row.index] == row.hash, "lookup is a permutation of crossmap");
        seen_idx.set(row.index);
        check(native_index(row.hash) == row.index, "round trip");
    }
    check(!native_index(0) && !native_index(~0ULL), "unknown hashes rejected");
    check(crossmap[idx(NativeIndex::WAIT)] == 0x4EDE34FBADD967A6ULL && crossmap[idx(NativeIndex::TIMESTEP)] == 0x50597EE2ULL, "index/hash agreement");
    check(native_index(last_registered_probe).has_value(), "readiness probe is a known native");

    install(NativeIndex::WAIT, &h_record);            install(NativeIndex::TIMERA, &h_int7);
    install(NativeIndex::SIN, &h_float);              install(NativeIndex::VMAG, &h_record);
    install(NativeIndex::SHIFT_LEFT, &h_dirty_result); install(NativeIndex::GET_ANIM_SCENE_ORIGIN, &h_vector_arg);
    install(NativeIndex::SQRT, &h_vec);               install(NativeIndex::TIMERB, &h_nested);


    NativeTable::unbind();
    check(!NativeTable::registration_complete(Resolver{}), "no resolver means not ready");
    { NativeInvoker::Scope s; check(s.active(), "scope");
      natives::BUILTIN::WAIT(1); check(NativeInvoker::last_error() == Error::disabled, "unbound table refuses calls"); }
    const auto sum = NativeTable::bind(good);
    check(sum.total == native_total && sum.usable == installed.size() + 1 && sum.missing == native_total - installed.size() - 1, "bind summary");
    check(NativeTable::registration_complete(good) && NativeInvoker::handler(idx(NativeIndex::WAIT)) == &h_record, "ready + handler lookup");
    reset();
    natives::BUILTIN::WAIT(1);
    check(NativeInvoker::last_error() == Error::disabled && calls == 0, "calls outside Scope are disabled");


    {
        NativeInvoker::Scope s;
        natives::BUILTIN::WAIT(-1);
        check(calls == 1 && seen_count == 1 && seen[0] == 0xFFFFFFFFULL, "negative int zero-extended");
        check(natives::BUILTIN::TIMERA() == 7, "int return");
        check(natives::BUILTIN::SIN(1.25f) == 2.5f && as_f(seen[0]) == 1.25f && seen[0] >> 32 == 0, "float arg and return");
        const auto before = calls;
        check(natives::BUILTIN::SHIFT_LEFT(1, 2) == 0 && calls == before + 1, "unwritten result reads as zero (no stale cells)");
        natives::BUILTIN::VMAG(1.f, 2.f, 3.f);
        check(seen_count == 3 && as_f(seen[2]) == 3.f, "three floats");
        const auto v = natives::BUILTIN::SQRT(4.f);
        (void)v;
        std::uint64_t out[4]{};
        const std::uint64_t in[1]{0};
        check(NativeInvoker::call_cells(idx(NativeIndex::SQRT), in, out) == Error::ok, "call_cells ok");
        float xyz[3]; for (int i = 0; i < 3; ++i) xyz[i] = as_f(out[i]);
        check(xyz[0] == 1.5f && xyz[1] == -2.5f && xyz[2] == 3.5f, "three-cell vector return");

        CallFrame f; f.push(true); f.push(std::uint8_t{9}); f.push(static_cast<const char*>(nullptr)); f.push(nullptr);
        check(f.valid() && f.context()->args[0] == 1 && f.context()->args[1] == 9 && f.context()->args[2] == 0 && f.context()->arg_count == 4, "bool/byte/pointer cells");
    }


    { reset(); NativeInvoker::Scope s;
      natives::BUILTIN::COS(1.f);
      check(NativeInvoker::last_error() == Error::unknown_hash && calls == 0 && !NativeInvoker::faulted(), "unregistered native is rejected, not called");
      check(NativeInvoker::handler(idx(NativeIndex::COS)) == nullptr && !NativeTable::usable(native_total), "no handler exposed"); }


    { reset(); NativeInvoker::Scope s;
      std::uint64_t cells[CallFrame::max_args + 1]{}; std::uint64_t out[1]{};
      check(NativeInvoker::call_cells(idx(NativeIndex::WAIT), std::span<const std::uint64_t>(cells, CallFrame::max_args), out) == Error::ok, "40 args fit");
      check(NativeInvoker::call_cells(idx(NativeIndex::WAIT), std::span<const std::uint64_t>(cells, CallFrame::max_args + 1), out) == Error::argument_overflow, "41 args rejected");
      check(calls == 1, "overflowing call never reached the handler"); }


    { reset(); NativeInvoker::Scope s; ScrVector a, b;
      natives::ANIMSCENE::GET_ANIM_SCENE_ORIGIN(1, &a, &b, 2);
      check(calls == 1 && fix_calls == 1 && !NativeInvoker::faulted(), "FixVectors runs after a vector write");
      mode = 1; natives::ANIMSCENE::GET_ANIM_SCENE_ORIGIN(1, &a, &b, 2);
      check(fix_calls == 1 && NativeInvoker::last_error() == Error::backend_fault && NativeInvoker::faulted(), "count beyond context capacity is never given to the engine");
      reset(); mode = 2; natives::ANIMSCENE::GET_ANIM_SCENE_ORIGIN(1, &a, &b, 2);
      check(fix_calls == 0 && NativeInvoker::faulted(), "negative count rejected");
      reset(); NativeTable::bind(Resolver{&resolve, nullptr});
      natives::ANIMSCENE::GET_ANIM_SCENE_ORIGIN(1, &a, &b, 2);
      check(NativeInvoker::last_error() == Error::backend_fault, "vector data without a bound FixVectors is a fault");

      reset(); mode = 0; install(NativeIndex::VMAG2, &h_vector_arg); NativeTable::bind(good);
      natives::BUILTIN::VMAG2(1.f, 2.f, 3.f);
      check(fix_calls == 1, "runtime data_count, not the signature flag, decides"); }


    { reset(); NativeInvoker::Scope s;

      check(natives::BUILTIN::TIMERB() == static_cast<std::int32_t>(Error::reentrant), "nested native call reports reentrant");
      std::thread t([] { natives::BUILTIN::WAIT(1); check(NativeInvoker::last_error() == Error::wrong_thread, "other thread rejected"); });
      t.join();
      NativeInvoker::set_dispatch(&failing);
      natives::BUILTIN::WAIT(1);
      check(NativeInvoker::faulted() && NativeInvoker::last_error() == Error::backend_fault, "dispatch failure latches a fault");
      NativeInvoker::set_dispatch(nullptr);
      const int before = calls; natives::BUILTIN::WAIT(1);
      check(calls == before && NativeInvoker::last_error() == Error::backend_fault, "latched fault blocks further dispatch");
      NativeInvoker::reset_fault();
      natives::BUILTIN::WAIT(1); check(!NativeInvoker::faulted() && NativeInvoker::last_error() == Error::ok, "recovers after reset"); }
    { NativeInvoker::Scope a; NativeInvoker::Scope b; check(a.active() && !b.active(), "only one scope owner"); }

    std::cout << "RDR2 external RDR2 reference-derived native invoker tests passed\n";
}
