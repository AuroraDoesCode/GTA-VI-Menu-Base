#pragma once
// Used only by the host-side ImGui smoke test; never a plugin include path.
using HWND=void*;
struct IDirect3DDevice9;
using ID3DDevice=IDirect3DDevice9;
struct PresentParameters;
struct ID3DHookService;
struct ID3DDeviceHook {
    virtual void OnCreateDevice(ID3DDevice*,PresentParameters*)=0;
    virtual void OnResetDevice(ID3DDevice*,PresentParameters*)=0;
    virtual void OnLostDevice(ID3DDevice*)=0;
    virtual void OnDestroyDevice(ID3DDevice*)=0;
    virtual void OnRender(ID3DDevice*)=0;
    virtual ~ID3DDeviceHook()=default;
};
