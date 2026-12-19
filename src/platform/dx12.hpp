#pragma once
#include <windows.h>
#include <d3d12.h>
#include <dxgi1_4.h>
#include <wrl/client.h>
#include <array>
#include <filesystem>
#include <map>
#include <string>
#include <imgui.h>
#ifdef AURORA_INDEPENDENT_DLL
#include <dcomp.h>
#endif
namespace aurora {
class Dx12 {
    template <class T> using Ptr = Microsoft::WRL::ComPtr<T>;
    static constexpr UINT BufferCount = 2, DescriptorCount = 128;
    Ptr<ID3D12Device> device_;
    Ptr<ID3D12CommandQueue> queue_;
    Ptr<IDXGISwapChain3> swap_;
    Ptr<ID3D12DescriptorHeap> rtv_, srv_;
    Ptr<ID3D12CommandAllocator> allocator_;
    Ptr<ID3D12GraphicsCommandList> list_;
    Ptr<ID3D12Fence> fence_;
    std::array<Ptr<ID3D12Resource>, BufferCount> back_;
    HANDLE event_ = nullptr;
    HANDLE frame_latency_event_ = nullptr;
    UINT swap_flags_ = 0;
    UINT rtv_stride_ = 0, srv_stride_ = 0, width_ = 0, height_ = 0;
    UINT64 serial_ = 0;
    std::array<bool, DescriptorCount> used_{};
    struct Texture {
        Ptr<ID3D12Resource> resource;
        UINT descriptor;
    };
    std::map<std::filesystem::path, Texture> textures_;
    bool imgui_win32_ = false, imgui_dx12_ = false, imgui_context_ = false;
    bool attached_ = false, composition_ = false;
#ifdef AURORA_INDEPENDENT_DLL
    Ptr<IDCompositionDevice> composition_device_;
    Ptr<IDCompositionTarget> composition_target_;
    Ptr<IDCompositionVisual> composition_visual_;
#endif
    DXGI_FORMAT target_format_ = DXGI_FORMAT_R8G8B8A8_UNORM;
    ImGuiContext* context_ = nullptr;
    void init_resources(HWND window);
    void targets();
    void execute();
    UINT alloc();
    D3D12_CPU_DESCRIPTOR_HANDLE cpu(UINT index) const;
    D3D12_GPU_DESCRIPTOR_HANDLE gpu(UINT index) const;

  public:
    Dx12() = default;
    ~Dx12();
    Dx12(const Dx12&) = delete;
    Dx12& operator=(const Dx12&) = delete;
    void init(HWND window, UINT width, UINT height);
#ifdef AURORA_INDEPENDENT_DLL
    void init_composition(HWND window, UINT width, UINT height);
    bool compositor_paced() const noexcept { return frame_latency_event_ != nullptr; }
    bool wait_composition_frame() noexcept;
#endif
    bool composition() const noexcept {
        return composition_;
    }
    void attach(HWND window, ID3D12CommandQueue* queue, DXGI_FORMAT format);
    void render_overlay(IDXGISwapChain3* swap);
    void make_current();
    void wait();
    void resize(UINT width, UINT height);
    void frame();
    void frame_overlay(HWND window, UINT width, UINT height, bool f7, bool show_cursor, float wheel_x = 0.f,
                       float wheel_y = 0.f);
    HRESULT render();
    ImTextureID image(const std::filesystem::path& root, const std::filesystem::path& relative);
};
}
