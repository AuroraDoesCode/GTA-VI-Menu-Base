#pragma once
#include <NativeContext.h>
#include <Game.h>
#include <ScriptingNatives.h>
#include <ScriptingEnums.h>
#include <cstring>
#include <stdexcept>
#include <type_traits>
#include <string>

namespace iv::native {
using namespace Scripting;
// Aru's SDK owns hash resolution and the native context ABI. Use its checked
// game resolver directly so unresolved hashes don't masquerade as success.
// No scanning, memory offsets or SpeedyInvoke self-rewriting code.
class ZeroedContext final : public NativeContext {
public:
    ZeroedContext() { std::memset(m_pReturn, 0, 16 * sizeof(u32)); }
};
template<unsigned Hash, typename Result = void, typename... Args>
Result call(Args... args) {
    static_assert(sizeof...(args) <= 16);
    static_assert(((sizeof(Args) <= sizeof(u32)) && ...));
    using NativeHandler = void (__cdecl*)(GameTypes::scrNativeCallContext*);
    // Resolve each call through the patched ScriptHook API; no cross-save
    // caching of native addresses. Most 0.5.1 exports are C++ mangled symbols.
    auto handler = reinterpret_cast<NativeHandler>(::Game::GetNativeAddressFromHash(Hash));
    if (!handler) throw std::runtime_error("ScriptHook could not resolve native hash " + std::to_string(Hash));
    ZeroedContext ctx;
    (ctx.Push(args), ...);
    handler(&ctx);
    if constexpr (std::is_void_v<Result>) {
        (void)ctx.GetResult<u32>(); // SDK performs vector-output copyback here.
    } else {
        return ctx.GetResult<Result>();
    }
}
template<unsigned Hash, typename... Args>
bool yes(Args... args) { return call<Hash,b8>(args...); }

}
