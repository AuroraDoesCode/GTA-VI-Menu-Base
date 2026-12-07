#include "dashboard.hpp"
#include <imgui_impl_win32.h>
#include <filesystem>
#include <exception>
#include <stdexcept>
#include <objbase.h>
#include <vector>
extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND, UINT, WPARAM, LPARAM);
namespace {
UINT resize_w = 0, resize_h = 0;
bool minimized = false;
LRESULT CALLBACK window_proc(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (ImGui::GetCurrentContext() && ImGui_ImplWin32_WndProcHandler(h, m, w, l))
        return 1;
    switch (m) {
    case WM_SIZE:
        minimized = (w == SIZE_MINIMIZED);
        if (!minimized) {
            resize_w = LOWORD(l);
            resize_h = HIWORD(l);
        }
        return 0;
    case WM_GETMINMAXINFO: {
        auto* info = reinterpret_cast<MINMAXINFO*>(l);
        info->ptMinTrackSize = {900, 650};
        return 0;
    }
    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;
    default:
        return DefWindowProcW(h, m, w, l);
    }
}
std::filesystem::path exe_dir() {
    std::vector<wchar_t> b(32768);
    DWORD n = GetModuleFileNameW(nullptr, b.data(), static_cast<DWORD>(b.size()));
    if (!n || n >= b.size())
        throw std::runtime_error("cannot locate executable");
    return std::filesystem::path(std::wstring(b.data(), n)).parent_path();
}
} // namespace
int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR, int show) {
    HRESULT com = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    if (FAILED(com)) {
        MessageBoxW(nullptr, L"COM initialisation failed", L"AuroraVI", MB_ICONERROR);
        return 1;
    }
    HWND window = nullptr;
    int result = 0;
    try {
        ImGui_ImplWin32_EnableDpiAwareness();
        WNDCLASSW wc{};
        wc.lpfnWndProc = window_proc;
        wc.hInstance = instance;
        wc.lpszClassName = L"AuroraVI.Foundation";
        wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
        if (!RegisterClassW(&wc))
            throw std::runtime_error("register window failed");
        RECT r{0, 0, 1600, 900};
        AdjustWindowRect(&r, WS_OVERLAPPEDWINDOW, FALSE);
        window = CreateWindowExW(0, wc.lpszClassName, L"AuroraVI | Foundation 0.1.0", WS_OVERLAPPEDWINDOW,
                                 CW_USEDEFAULT, CW_USEDEFAULT, r.right - r.left, r.bottom - r.top, nullptr,
                                 nullptr, instance, nullptr);
        if (!window)
            throw std::runtime_error("create window failed");
        {
            aurora::Dx12 graphics;
            RECT client{};
            GetClientRect(window, &client);
            graphics.init(window, client.right, client.bottom);
            auto root = exe_dir();
            aurora::Scripts scripts(root / L"scripts");
            aurora::Dashboard dashboard(graphics, scripts, root / L"assets");
            ShowWindow(window, show);
            UpdateWindow(window);
            bool done = false;
            while (!done) {
                MSG msg;
                while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
                    if (msg.message == WM_QUIT) {
                        done = true;
                        break;
                    }
                    TranslateMessage(&msg);
                    DispatchMessageW(&msg);
                }
                if (done)
                    break;
                if (minimized) {
                    WaitMessage();
                    continue;
                }
                if (resize_w && resize_h) {
                    graphics.resize(resize_w, resize_h);
                    resize_w = resize_h = 0;
                }
                graphics.frame();
                dashboard.draw();
                graphics.render();
            }
            graphics.wait();
        }
    } catch (const std::exception& e) {
        MessageBoxA(nullptr, e.what(), "AuroraVI startup/render error", MB_ICONERROR);
        result = 1;
    }
    if (window && IsWindow(window))
        DestroyWindow(window);
    UnregisterClassW(L"AuroraVI.Foundation", instance);
    CoUninitialize();
    return result;
}
