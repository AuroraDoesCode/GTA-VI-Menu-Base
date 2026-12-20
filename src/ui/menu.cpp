#include "ui/menu.hpp"
#include "ui/theme.hpp"
#include "ui/navigation.hpp"
#include "aurora_iv_icons_embedded.hpp"
#include "core/branding.hpp"
#include "game/iv_game.hpp"
#include "game/catalog.hpp"
#include "log.hpp"
#include <ScriptHookManager.h>
#include <imgui.h>
#include <backends/imgui_impl_dx9.h>
#include <backends/imgui_impl_win32.h>
#include <algorithm>
#include <cmath>
#include <fstream>
#include <iomanip>
#include <cstring>
#include <cctype>
#include <limits>
#include <cstdio>
#include <atomic>
#include <initializer_list>

namespace iv {
namespace {
bool held(int vk) { return (GetAsyncKeyState(vk)&0x8000)!=0; }
// A process-local filter for GTA's existing window. No focus/activation calls,
// injection, DirectInput hooks or replacement game window. Async key polling
// continues to feed the trainer even when the original WndProc is not called.
std::atomic<HWND> filteredWindow{};
std::atomic<WNDPROC> previousProc{};
std::atomic<bool> blockMessages{};
std::atomic<unsigned long long> captureDeadline{};
std::atomic<long> wheelDelta{};
LRESULT CALLBACK trainerWindowProc(HWND window,UINT msg,WPARAM w,LPARAM l) {
    const auto previous=previousProc.load();
    if(msg==WM_KILLFOCUS||msg==WM_DESTROY||msg==WM_NCDESTROY|| (msg==WM_ACTIVATEAPP&&!w)) blockMessages.store(false);
    if(window==filteredWindow.load()&&blockMessages.load()&&GetTickCount64()<=captureDeadline.load()) {
        if(msg==WM_MOUSEWHEEL) {wheelDelta.fetch_add(GET_WHEEL_DELTA_WPARAM(w));return 0;}
        // Allow Alt+Tab/Alt+F4 and OS focus/paint/resize/device notifications.
        if(msg==WM_SYSKEYDOWN||msg==WM_SYSKEYUP) {
            if(w!=VK_TAB&&w!=VK_F4&&w!=VK_MENU)return 0;
        } else if(msg==WM_INPUT) return DefWindowProcW(window,msg,w,l);
        else if((msg>=WM_KEYFIRST&&msg<=WM_KEYLAST)||(msg>=WM_MOUSEFIRST&&msg<=WM_MOUSELAST)) {
            if(msg==WM_XBUTTONDOWN||msg==WM_XBUTTONUP||msg==WM_XBUTTONDBLCLK)return TRUE;
            return 0;
        }
    }
    return previous?CallWindowProcW(previous,window,msg,w,l):DefWindowProcW(window,msg,w,l);
}
bool installFilter(HWND window) {
    if(filteredWindow.load()==window&&previousProc.load())return true;
    // If another mod has chained above our filter, do not replace that chain or
    // install our callback twice. Fall back to the script-thread input lock.
    if(filteredWindow.load()&&IsWindow(filteredWindow.load()))return false;
    auto original=reinterpret_cast<WNDPROC>(GetWindowLongPtrW(window,GWLP_WNDPROC));
    if(!original||original==trainerWindowProc)return false;
    previousProc.store(original);filteredWindow.store(window);
    SetLastError(0);
    const auto old=SetWindowLongPtrW(window,GWLP_WNDPROC,reinterpret_cast<LONG_PTR>(trainerWindowProc));
    if(!old&&GetLastError()!=0){filteredWindow.store(nullptr);previousProc.store(nullptr);return false;}
    if(old) previousProc.store(reinterpret_cast<WNDPROC>(old));
    return true;
}
void detachFilter(HWND window) {
    blockMessages.store(false);wheelDelta.store(0);
    if(!window||window!=filteredWindow.load())return;
    if(IsWindow(window)&&reinterpret_cast<WNDPROC>(GetWindowLongPtrW(window,GWLP_WNDPROC))==trainerWindowProc) {
        SetLastError(0);
        const auto old=SetWindowLongPtrW(window,GWLP_WNDPROC,reinterpret_cast<LONG_PTR>(previousProc.load()));
        if(old||GetLastError()==0) {filteredWindow.store(nullptr);previousProc.store(nullptr);}
    } else if(!IsWindow(window)) {filteredWindow.store(nullptr);previousProc.store(nullptr);}
}

}
bool Menu::attach() {
    if (service_) return true;
    service_ = ScriptHookManager::RequestService<ID3DHookService>("D3DHook");
    if (!service_) {
        log("ScriptHook D3DHook service unavailable. No custom hooks installed.");
        return false;
    }
    service_->AddDeviceHook(this);
    log("Direct3D service registered.");
    return true;
}
void Menu::detach() {
    if (service_) {
        auto* service=service_;
        service_=nullptr;
        service->RemoveDeviceHook(this);
    }
    std::lock_guard lock(renderMutex_);
    shutdown();
    f4Held_=false;
    lost_=false;
    initFailed_=false;
}
void Menu::OnCreateDevice(ID3DDevice*,PresentParameters*) {
    std::lock_guard lock(renderMutex_);
    lost_=false; initFailed_=false;
}
void Menu::OnResetDevice(ID3DDevice* device,PresentParameters*) {
    std::lock_guard lock(renderMutex_);
    lost_=false; initFailed_=false;
    if (context_ && device == device_) {
        ImGui::SetCurrentContext(context_);
        ImGui_ImplDX9_CreateDeviceObjects();
    }
}
void Menu::OnLostDevice(ID3DDevice* device) {
    std::lock_guard lock(renderMutex_);
    if (context_ && device == device_) {
        ImGui::SetCurrentContext(context_);
        ImGui_ImplDX9_InvalidateDeviceObjects();
    }
    lost_=true; open_=false;blockMessages.store(false);bridge_.setControls({});
}
void Menu::OnDestroyDevice(ID3DDevice*) {
    std::lock_guard lock(renderMutex_);
    shutdown(); lost_=false; initFailed_=false;
}
bool Menu::initialize(IDirect3DDevice9* device) {
    D3DDEVICE_CREATION_PARAMETERS cp{};
    if (!device || FAILED(device->GetCreationParameters(&cp)) || !IsWindow(cp.hFocusWindow)) return false;
    window_=cp.hFocusWindow;
    const auto root=gameDirectory();
    prefs_=branding::dataFile(root,branding::File::Preferences);
    locationsFile_=branding::dataFile(root,branding::File::Locations);
    imguiIni_=branding::dataFile(root,branding::File::Layout).string();
    context_=ImGui::CreateContext();
    ImGui::SetCurrentContext(context_);
    auto& io=ImGui::GetIO();
    io.IniFilename=imguiIni_.c_str();
    const auto priorLayout=branding::readFile(root,branding::File::Layout).string();
    if(priorLayout!=imguiIni_) ImGui::LoadIniSettingsFromDisk(priorLayout.c_str());
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard | ImGuiConfigFlags_NoMouseCursorChange;
    io.LogFilename=nullptr;
    ImGui::StyleColorsDark(); theme(); load(); loadLocations();
    wchar_t windows[MAX_PATH]{};
    if(GetWindowsDirectoryW(windows,MAX_PATH)>0) {
        const auto font=(std::filesystem::path(windows)/L"Fonts"/L"segoeui.ttf").string();
        if(std::filesystem::exists(font)) io.Fonts->AddFontFromFileTTF(font.c_str(),18.f);
    }
    if(io.Fonts->Fonts.empty()) { ImFontConfig cfg; cfg.SizePixels=16.f; io.Fonts->AddFontDefault(&cfg); }
    aurora::mergeIcons(io, aurora::embeddedIcons, sizeof(aurora::embeddedIcons));
    io.FontGlobalScale=uiScale_;
    if (!ImGui_ImplWin32_Init(window_)) {
        ImGui::DestroyContext(context_); context_=nullptr; window_=nullptr; return false;
    }
    if (!ImGui_ImplDX9_Init(device)) {
        ImGui_ImplWin32_Shutdown(); ImGui::DestroyContext(context_); context_=nullptr; window_=nullptr; return false;
    }
    device_=device;
    inputFilterInstalled_=installFilter(window_);
    log(inputFilterInstalled_?"Game-window input filter installed.":"Window filter unavailable; trainer uses native control lock.");
    log("Dear ImGui Win32 / Direct3D 9 initialized. F4 toggles menu.");
    return true;
}
void Menu::shutdown() {
    bridge_.setControls({});detachFilter(window_);inputFilterInstalled_=false;
    if (context_) {
        ImGui::SetCurrentContext(context_);
        ImGui_ImplDX9_Shutdown();
        ImGui_ImplWin32_Shutdown();
        ImGui::DestroyContext(context_);
    }
    context_=nullptr; device_=nullptr; window_=nullptr; open_=false;
}
void Menu::theme() { aurora::applyTheme(); }
void Menu::pollInput(bool focused) {
    auto& io=ImGui::GetIO();
    // Poll physical input from the render callback. No input from other apps.
    struct Binding { ImGuiKey key; int vk; };
    static constexpr Binding keys[]={
        {ImGuiKey_Tab,VK_TAB},{ImGuiKey_LeftArrow,VK_LEFT},{ImGuiKey_RightArrow,VK_RIGHT},
        {ImGuiKey_UpArrow,VK_UP},{ImGuiKey_DownArrow,VK_DOWN},{ImGuiKey_Enter,VK_RETURN},
        {ImGuiKey_Space,VK_SPACE},{ImGuiKey_Escape,VK_ESCAPE},
        {ImGuiKey_Backspace,VK_BACK},{ImGuiKey_Delete,VK_DELETE},{ImGuiKey_Insert,VK_INSERT},
        {ImGuiKey_Home,VK_HOME},{ImGuiKey_End,VK_END},
        {ImGuiKey_PageUp,VK_PRIOR},{ImGuiKey_PageDown,VK_NEXT},
        {ImGuiKey_LeftCtrl,VK_LCONTROL},{ImGuiKey_RightCtrl,VK_RCONTROL},
        {ImGuiKey_LeftShift,VK_LSHIFT},{ImGuiKey_RightShift,VK_RSHIFT},
        {ImGuiKey_LeftAlt,VK_LMENU},{ImGuiKey_RightAlt,VK_RMENU}
    };
    for (auto binding : keys) io.AddKeyEvent(binding.key,focused && held(binding.vk));
    io.AddKeyEvent(ImGuiMod_Ctrl,focused&&held(VK_CONTROL));
    io.AddKeyEvent(ImGuiMod_Shift,focused&&held(VK_SHIFT));
    io.AddKeyEvent(ImGuiMod_Alt,focused&&held(VK_MENU));
    for(int i=0;i<26;++i) io.AddKeyEvent(static_cast<ImGuiKey>(ImGuiKey_A+i),focused&&held('A'+i));
    for(int i=0;i<10;++i) io.AddKeyEvent(static_cast<ImGuiKey>(ImGuiKey_0+i),focused&&held('0'+i));
    // Translate printable edges independently of the window-message filter.
    BYTE state[256]{};
    for(int i=0;i<256;++i) if(focused&&held(i)) state[i]=0x80;
    state[VK_CAPITAL]|=GetKeyState(VK_CAPITAL)&1;
    state[VK_NUMLOCK]|=GetKeyState(VK_NUMLOCK)&1;
    const auto layout=GetKeyboardLayout(GetWindowThreadProcessId(window_,nullptr));
    for(int i=0;i<256;++i) {
        const bool down=(state[i]&0x80)!=0;
        const bool printable=i==VK_SPACE||(i>='0'&&i<='9')||(i>='A'&&i<='Z')||
            (i>=VK_NUMPAD0&&i<=VK_DIVIDE)||(i>=VK_OEM_1&&i<=VK_OEM_8)||i==VK_OEM_102;
        if(printable&&down&&!keyPressed_[i]&&io.WantTextInput&&(!state[VK_CONTROL]||state[VK_RMENU])) {
            wchar_t chars[8]{};
            const int n=ToUnicodeEx(i,MapVirtualKeyExW(i,MAPVK_VK_TO_VSC,layout),state,chars,8,4,layout);
            for(int j=0;j<n;++j) io.AddInputCharacterUTF16(static_cast<ImWchar16>(chars[j]));
        }
        keyPressed_[i]=down;
    }
    const long wheel=wheelDelta.exchange(0);
    if(focused&&wheel)io.AddMouseWheelEvent(0.f,static_cast<float>(wheel)/WHEEL_DELTA);
    POINT cursor{};
    if (focused && GetCursorPos(&cursor) && ScreenToClient(window_,&cursor))
        io.AddMousePosEvent(static_cast<float>(cursor.x),static_cast<float>(cursor.y));
    for (int i=0;i<3;++i) {
        constexpr int buttons[]={VK_LBUTTON,VK_RBUTTON,VK_MBUTTON};
        io.AddMouseButtonEvent(i,focused&&held(buttons[i]));
    }
}
void Menu::OnRender(ID3DDevice* device) {
    std::lock_guard lock(renderMutex_);
    if (lost_ || !device) return;
    if (context_ && device_!=device) shutdown();
    if (!context_) {
        if(initFailed_) return;
        try {
            if (!initialize(device)) { initFailed_=true; log("ImGui device initialization failed."); return; }
        } catch (...) { initFailed_=true; shutdown(); log("ImGui initialization exception."); return; }
    }
    ImGui::SetCurrentContext(context_);
    const HWND foreground=GetForegroundWindow();
    const bool focused=foreground && (foreground==window_ || foreground==GetAncestor(window_,GA_ROOT));
    const bool f4=held(VK_F4);
    const bool toggled=focused && f4 && !f4Held_;
    if(toggled) open_=!open_;
    f4Held_=f4;
    if (!focused) open_=false;
    publishControls(focused);
    ImGui_ImplDX9_NewFrame();
    ImGui_ImplWin32_NewFrame();
    // Continue sending key-release events on hidden frames for clean reopening.
    pollInput(focused&&open_);
    ImGui::GetIO().MouseDrawCursor=open_;
    ImGui::NewFrame();
    const auto snapshot=bridge_.view();
    if(focused&&(speedometer_||snapshot.advanced.studio.trainDriverSerial)) speedometer(snapshot);
    if(open_) {
        if(toggled) ImGui::SetNextWindowFocus();
        draw();
    }
    publishControls(focused); // Also release immediately if the window close button was used.
    ImGui::Render();
    if(open_ || (focused&&snapshot.player.ready&&((speedometer_&&snapshot.player.car)||snapshot.advanced.studio.trainDriverSerial))) ImGui_ImplDX9_RenderDrawData(ImGui::GetDrawData());
}
void Menu::publishControls(bool focused) {
    ControlInput input{};
    input.captured=Clock::now();
    input.menuCapture=focused&&open_&&inputPriority_;
    captureDeadline.store(GetTickCount64()+250ULL);
    blockMessages.store(input.menuCapture&&inputFilterInstalled_);
    if(focused&&!open_) {
        auto axis=[](int plus,int minus){return (held(plus)?1.f:0.f)-(held(minus)?1.f:0.f);};
        input.forward=axis(VK_NUMPAD8,VK_NUMPAD2);
        input.strafe=axis(VK_NUMPAD6,VK_NUMPAD4);
        input.vertical=axis(VK_NUMPAD9,VK_NUMPAD3);
        input.yaw=axis(VK_NUMPAD7,VK_NUMPAD1);
        input.pitch=axis(VK_UP,VK_DOWN);
        input.fast=held(VK_SHIFT);
        input.train={true,held('W'),held('S'),held(VK_SPACE),held('R'),held('F'),held('C')};
    }
    bridge_.setControls(input);
}
void Menu::submit(Command c) {
    uiNotice_=bridge_.submit(c) ? "" : "Script queue full. Try again next frame.";
}
void Menu::load() {
    std::ifstream f(branding::readFile(prefs_.parent_path(),branding::File::Preferences));
    int version{},page{},model{},weapon{},weather{},hour{},minute{};
    Vec3 v{};
    if(f>>version>>page>>model>>weapon>>weather>>hour>>minute>>v.x>>v.y>>v.z && (version>=1&&version<=4)) {
        if(version==1) { if(page==3) page=4; else if(page==4) page=5; else if(page==5) page=8; }
        page_=std::clamp(page,0,static_cast<int>(std::size(aurora::pages))-1);
        model_=std::clamp(model,0,static_cast<int>(vehicleNames.size())-1);
        weapon_=std::clamp(weapon,0,static_cast<int>(weaponNames.size())-1);
        weather_=std::clamp(weather,0,static_cast<int>(weatherNames.size())-1);
        hour_=std::clamp(hour,0,23); minute_=std::clamp(minute,0,59);
        if(std::isfinite(v.x)&&std::isfinite(v.y)&&std::isfinite(v.z)) coordinates_=v;
        if(version>=2) {
            bool speedo{},mph{}; float scale{};
            if(f>>speedo>>mph>>scale&&std::isfinite(scale)) { speedometer_=speedo; mph_=mph; uiScale_=std::clamp(scale,.8f,1.5f); if(version>=3){bool priority{};if(f>>priority)inputPriority_=priority;} }
        }
        if(version>=4) { unsigned mask{}; if(f>>mask) collapsedGroups_=mask&aurora::allGroupsMask; }
    }
}
void Menu::save() {
    std::ofstream f(prefs_,std::ios::trunc);
    f<<4<<' '<<page_<<' '<<model_<<' '<<weapon_<<' '<<weather_<<' '<<hour_<<' '<<minute_<<' '
        <<std::setprecision(9)<<coordinates_.x<<' '<<coordinates_.y<<' '<<coordinates_.z<<' '
        <<speedometer_<<' '<<mph_<<' '<<uiScale_<<' '<<inputPriority_<<' '<<collapsedGroups_<<'\n';
    f.flush();
    uiNotice_=f?"Menu preferences saved.":"Could not write menu preferences.";
}
void Menu::loadLocations() {
    locations_.clear(); selectedLocation_=-1;
    std::ifstream f(branding::readFile(locationsFile_.parent_path(),branding::File::Locations));
    Location loc;
    while(f>>std::quoted(loc.name)>>loc.position.x>>loc.position.y>>loc.position.z) {
        if(!loc.name.empty()&&std::isfinite(loc.position.x)&&std::isfinite(loc.position.y)&&std::isfinite(loc.position.z)) locations_.push_back(loc);
    }
}
bool Menu::saveLocations() {
    auto temp=locationsFile_; temp+=L".tmp";
    std::ofstream f(temp,std::ios::trunc);
    for(const auto& loc:locations_) f<<std::quoted(loc.name)<<' '<<std::setprecision(9)
        <<loc.position.x<<' '<<loc.position.y<<' '<<loc.position.z<<'\n';
    f.flush(); const bool ok=static_cast<bool>(f); f.close();
    if(!ok||!MoveFileExW(temp.c_str(),locationsFile_.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH)) {
        uiNotice_="Could not save locations."; return false;
    }
    uiNotice_="Saved locations updated."; return true;
}
}
