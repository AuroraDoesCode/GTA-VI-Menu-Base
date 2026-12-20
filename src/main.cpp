#include <windows.h>
#include <ScriptThread.h>
#include <ScriptHookManager.h>
#include <Version.h>
#include "core/trainer.hpp"
#include "game/iv_game.hpp"
#include "ui/menu.hpp"
#include "lua/lua_engine.hpp"
#include "log.hpp"
#include <exception>

namespace {
class TrainerThread final : public ScriptThread {
public:
    TrainerThread() : trainer_(game_,bridge_,iv::log), lua_(bridge_,luaControl_), menu_(bridge_,&luaControl_) {
        // The legacy SDK SetName signature takes writable char*.
        SetName(name_);
    }
protected:
    void OnStart() override {
        ScriptThread::OnStart();
        trainer_.resetSession();
        try {lua_.initialize(iv::gameDirectory()/L"AuroraIV.scripts");}catch(const std::exception& e){iv::log(std::string("Lua initialization: ")+e.what());}
        attached_=false; triedAttach_=false;
        iv::log("Aurora IV script started.");
    }
    void RunTick() override {
        // Initialise services only once the ScriptHook scheduler is running.
        try {
            if(!triedAttach_) {
                triedAttach_=true;
                attached_=menu_.attach();
            }
            trainer_.tick();
            try {lua_.tick(bridge_.view());}
            catch(const std::exception& e){iv::log(std::string("Lua service stopped: ")+e.what());lua_.shutdown();}
        }
        catch(const std::exception& e) { trainer_.fail(e.what()); }
        catch(...) { trainer_.fail("Unexpected script exception"); }
    }
    void OnKill() override {
        // Do not call game natives from this teardown callback.
        lua_.shutdown();
        if(attached_) menu_.detach();
        attached_=false; triedAttach_=false;
        trainer_.resetSession();
        iv::log("ScriptHook stopped the trainer thread.");
        ScriptThread::OnKill();
    }
private:
    char name_[20]="AuroraIV";
    iv::Bridge bridge_;
    iv::IvGame game_;
    iv::Trainer trainer_;
    iv::LuaControl luaControl_;
    iv::LuaEngine lua_;
    iv::Menu menu_;
    bool attached_{},triedAttach_{};
};
// Follow Aru's own SDK sample: register a static ScriptThread on ASI attach.
// Process-lifetime module; unloading/reloading an ASI while GTA IV is running
// is deliberately not supported.
TrainerThread thread;
}
BOOL APIENTRY DllMain(HMODULE,DWORD reason,LPVOID) {
    if(reason==DLL_PROCESS_ATTACH) {
        if(ScriptHookManager::GetScriptHookVersion()<ScriptHookVersion) return FALSE;
        ScriptHookManager::RegisterThread(&thread);
    }
    return TRUE;
}
