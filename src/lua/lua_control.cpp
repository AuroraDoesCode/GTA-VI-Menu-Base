#include "lua/lua_engine.hpp"
namespace iv {
bool LuaControl::submit(LuaRequest r) {
    std::lock_guard lock(mutex_);if(requests_.size()>=32)return false;
    requests_.push_back(std::move(r));return true;
}
std::vector<LuaRequest> LuaControl::drain() {
    std::lock_guard lock(mutex_);std::vector<LuaRequest> out;out.swap(requests_);return out;
}
LuaView LuaControl::view()const {std::lock_guard lock(mutex_);return view_;}
void LuaControl::publish(const LuaView& v){std::lock_guard lock(mutex_);view_=v;}

}
