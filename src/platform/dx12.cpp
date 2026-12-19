#include "platform/dx12.hpp"
#include "aurora_fontawesome_embedded.hpp"
#include <imgui_impl_win32.h>
#include <imgui_impl_dx12.h>
#include <wincodec.h>
#include <stdexcept>
#include <cstdio>
#include <cstring>
#include <vector>
#include <algorithm>
namespace aurora {
namespace {
constexpr DXGI_FORMAT Format = DXGI_FORMAT_R8G8B8A8_UNORM;
void check(HRESULT result, const char* operation) {
    if (FAILED(result)) {
        char code[32];
        std::snprintf(code, sizeof(code), "0x%08lX", static_cast<unsigned long>(result));
        throw std::runtime_error(std::string(operation) + " failed: " + code);
    }
}
D3D12_HEAP_PROPERTIES heap(D3D12_HEAP_TYPE type) {
    D3D12_HEAP_PROPERTIES p{};
    p.Type = type;
    p.CreationNodeMask = 1;
    p.VisibleNodeMask = 1;
    return p;
}
D3D12_RESOURCE_BARRIER transition(ID3D12Resource* resource, D3D12_RESOURCE_STATES before,
                                  D3D12_RESOURCE_STATES after) {
    D3D12_RESOURCE_BARRIER b{};
    b.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
    b.Transition.pResource = resource;
    b.Transition.StateBefore = before;
    b.Transition.StateAfter = after;
    b.Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
    return b;
}
}
#ifndef AURORA_GAME_PROXY
void Dx12::init(HWND window, UINT width, UINT height) {
    width_ = width;
    height_ = height;
    Ptr<IDXGIFactory4> factory;
    check(CreateDXGIFactory2(0, IID_PPV_ARGS(&factory)), "DXGI factory");
    check(D3D12CreateDevice(nullptr, D3D_FEATURE_LEVEL_11_0, IID_PPV_ARGS(&device_)), "D3D12 device");
    D3D12_COMMAND_QUEUE_DESC q{};
    q.Type = D3D12_COMMAND_LIST_TYPE_DIRECT;
    check(device_->CreateCommandQueue(&q, IID_PPV_ARGS(&queue_)), "graphics queue");
    DXGI_SWAP_CHAIN_DESC1 desc{};
    desc.Width = width;
    desc.Height = height;
    desc.Format = Format;
    desc.SampleDesc.Count = 1;
    desc.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    desc.BufferCount = BufferCount;
    desc.SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD;
    Ptr<IDXGISwapChain1> swap;
    check(factory->CreateSwapChainForHwnd(queue_.Get(), window, &desc, nullptr, nullptr, &swap), "swapchain");
    check(factory->MakeWindowAssociation(window, DXGI_MWA_NO_ALT_ENTER), "window association");
    check(swap.As(&swap_), "swapchain3");
    init_resources(window);
}
#endif
#ifdef AURORA_INDEPENDENT_DLL
void Dx12::init_composition(HWND window, UINT width, UINT height) {
    composition_ = true;
    target_format_ = DXGI_FORMAT_B8G8R8A8_UNORM;
    width_ = width;
    height_ = height;

    Ptr<IDXGIFactory4> factory;
    check(CreateDXGIFactory2(0, IID_PPV_ARGS(&factory)), "composition DXGI factory");
    check(D3D12CreateDevice(nullptr, D3D_FEATURE_LEVEL_11_0, IID_PPV_ARGS(&device_)), "composition device");
    D3D12_COMMAND_QUEUE_DESC q{};
    q.Type = D3D12_COMMAND_LIST_TYPE_DIRECT;
    check(device_->CreateCommandQueue(&q, IID_PPV_ARGS(&queue_)), "composition queue");
    DXGI_SWAP_CHAIN_DESC1 desc{};
    desc.Width = width;
    desc.Height = height;
    desc.Format = target_format_;
    desc.SampleDesc.Count = 1;
    desc.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    desc.BufferCount = BufferCount;
    desc.Scaling = DXGI_SCALING_STRETCH;
    desc.SwapEffect = DXGI_SWAP_EFFECT_FLIP_SEQUENTIAL;
    desc.AlphaMode = DXGI_ALPHA_MODE_PREMULTIPLIED;
    Ptr<IDXGISwapChain1> swap;
    desc.Flags = DXGI_SWAP_CHAIN_FLAG_FRAME_LATENCY_WAITABLE_OBJECT;
    HRESULT hr = factory->CreateSwapChainForComposition(queue_.Get(), &desc, nullptr, &swap);
    if (FAILED(hr)) {
        swap.Reset(); desc.Flags = 0;
        hr = factory->CreateSwapChainForComposition(queue_.Get(), &desc, nullptr, &swap);
    }
    check(hr, "composition swapchain");
    swap_flags_ = desc.Flags;
    check(swap.As(&swap_), "composition swapchain3");
    if (swap_flags_ && SUCCEEDED(swap_->SetMaximumFrameLatency(1)))
        frame_latency_event_ = swap_->GetFrameLatencyWaitableObject();
    check(DCompositionCreateDevice(nullptr, IID_PPV_ARGS(&composition_device_)), "DirectComposition device");
    check(composition_device_->CreateTargetForHwnd(window, TRUE, &composition_target_),
          "DirectComposition target");
    check(composition_device_->CreateVisual(&composition_visual_), "DirectComposition visual");
    check(composition_visual_->SetContent(swap_.Get()), "DirectComposition content");
    check(composition_target_->SetRoot(composition_visual_.Get()), "DirectComposition root");
    check(composition_device_->Commit(), "DirectComposition commit");
    init_resources(window);
}
bool Dx12::wait_composition_frame() noexcept {
    return frame_latency_event_ && WaitForSingleObject(frame_latency_event_, 50) == WAIT_OBJECT_0;
}
#endif
void Dx12::attach(HWND window, ID3D12CommandQueue* queue, DXGI_FORMAT format) {
    attached_ = true;
    target_format_ = format;
    queue_ = queue;
    check(queue_->GetDevice(IID_PPV_ARGS(&device_)), "game device");
    init_resources(window);
}
void Dx12::make_current() {
    ImGui::SetCurrentContext(context_);
}
void Dx12::init_resources(HWND window) {
    D3D12_DESCRIPTOR_HEAP_DESC h{};
    h.Type = D3D12_DESCRIPTOR_HEAP_TYPE_RTV;
    h.NumDescriptors = BufferCount;
    check(device_->CreateDescriptorHeap(&h, IID_PPV_ARGS(&rtv_)), "RTV heap");
    h.Type = D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV;
    h.NumDescriptors = DescriptorCount;
    h.Flags = D3D12_DESCRIPTOR_HEAP_FLAG_SHADER_VISIBLE;
    check(device_->CreateDescriptorHeap(&h, IID_PPV_ARGS(&srv_)), "SRV heap");
    rtv_stride_ = device_->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_RTV);
    srv_stride_ = device_->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV);
    check(device_->CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_DIRECT, IID_PPV_ARGS(&allocator_)),
          "command allocator");
    check(device_->CreateCommandList(0, D3D12_COMMAND_LIST_TYPE_DIRECT, allocator_.Get(), nullptr,
                                     IID_PPV_ARGS(&list_)),
          "command list");
    check(list_->Close(), "close command list");
    check(device_->CreateFence(0, D3D12_FENCE_FLAG_NONE, IID_PPV_ARGS(&fence_)), "fence");
    event_ = CreateEventW(nullptr, FALSE, FALSE, nullptr);
    if (!event_)
        throw std::runtime_error("cannot create fence event");
    if (!attached_)
        targets();
    IMGUI_CHECKVERSION();
    context_ = ImGui::CreateContext();
    ImGui::SetCurrentContext(context_);
    imgui_context_ = true;
    ImGuiIO& io = ImGui::GetIO();
    io.IniFilename = nullptr;
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;

    wchar_t windir[MAX_PATH]{};
    if (GetWindowsDirectoryW(windir, MAX_PATH)) {
        auto font = std::filesystem::path(windir) / L"Fonts" / L"segoeui.ttf";

        FILE* f = nullptr;
        if (_wfopen_s(&f, font.c_str(), L"rb") == 0 && f) {
            if (std::fseek(f, 0, SEEK_END) == 0) {
                long n = std::ftell(f);
                std::rewind(f);
                if (n > 0 && n < 16 * 1024 * 1024) {
                    void* data = IM_ALLOC(static_cast<std::size_t>(n));
                    if (data &&
                        std::fread(data, 1, static_cast<std::size_t>(n), f) == static_cast<std::size_t>(n))
                        io.Fonts->AddFontFromMemoryTTF(data, static_cast<int>(n), 19.0f);
                    else if (data)
                        IM_FREE(data);
                }
            }
            std::fclose(f);
        }
    }
    if (io.Fonts->Fonts.empty())
        io.Fonts->AddFontDefault();

    static const ImWchar icon_ranges[] = {0xe000, 0xf8ff, 0};
    ImFontConfig icons_config{};
    icons_config.MergeMode = true;
    icons_config.FontDataOwnedByAtlas = false;
    icons_config.OversampleH = 1;
    icons_config.OversampleV = 1;
    icons_config.GlyphMinAdvanceX = 17.f;
    io.Fonts->AddFontFromMemoryTTF(
        const_cast<unsigned char*>(icons::embedded_solid_font),
        static_cast<int>(sizeof(icons::embedded_solid_font)), 17.f,
        &icons_config, icon_ranges);
    if (!ImGui_ImplWin32_Init(window))
        throw std::runtime_error("ImGui Win32 init failed");
    imgui_win32_ = true;
    ImGui_ImplDX12_InitInfo info{};
    info.Device = device_.Get();
    info.CommandQueue = queue_.Get();
    info.NumFramesInFlight = BufferCount;
    info.RTVFormat = target_format_;
    info.DSVFormat = DXGI_FORMAT_UNKNOWN;
    info.UserData = this;
    info.SrvDescriptorHeap = srv_.Get();

    used_[0] = true;
    info.SrvDescriptorAllocFn = [](ImGui_ImplDX12_InitInfo* i, D3D12_CPU_DESCRIPTOR_HANDLE* c,
                                   D3D12_GPU_DESCRIPTOR_HANDLE* g) {
        auto& d = *static_cast<Dx12*>(i->UserData);
        *c = d.cpu(0);
        *g = d.gpu(0);
    };
    info.SrvDescriptorFreeFn = [](ImGui_ImplDX12_InitInfo*, D3D12_CPU_DESCRIPTOR_HANDLE,
                                  D3D12_GPU_DESCRIPTOR_HANDLE) {};
    if (!ImGui_ImplDX12_Init(&info))
        throw std::runtime_error("ImGui DX12 init failed");
    imgui_dx12_ = true;
}
void Dx12::targets() {
    auto handle = rtv_->GetCPUDescriptorHandleForHeapStart();
    for (UINT i = 0; i < BufferCount; i++) {
        check(swap_->GetBuffer(i, IID_PPV_ARGS(&back_[i])), "backbuffer");
        device_->CreateRenderTargetView(back_[i].Get(), nullptr, handle);
        handle.ptr += rtv_stride_;
    }
}
void Dx12::wait() {
    if (!queue_ || !fence_ || !event_)
        return;
    check(queue_->Signal(fence_.Get(), ++serial_), "signal");
    if (fence_->GetCompletedValue() < serial_) {
        check(fence_->SetEventOnCompletion(serial_, event_), "fence event");
        if (WaitForSingleObject(event_, 10000) != WAIT_OBJECT_0)
            throw std::runtime_error("GPU fence timeout");
    }
}
void Dx12::execute() {
    check(list_->Close(), "close list");
    ID3D12CommandList* lists[] = {list_.Get()};
    queue_->ExecuteCommandLists(1, lists);
}
void Dx12::resize(UINT w, UINT h) {
    if (!swap_ || !w || !h || (w == width_ && h == height_))
        return;
    wait();
    for (auto& b : back_)
        b.Reset();
    check(swap_->ResizeBuffers(BufferCount, w, h, target_format_, swap_flags_), "resize buffers");
    width_ = w;
    height_ = h;
    targets();
}
void Dx12::frame() {
    make_current();
    ImGui_ImplDX12_NewFrame();
    ImGui_ImplWin32_NewFrame();
    ImGui::NewFrame();
}
void Dx12::frame_overlay(HWND window, UINT width, UINT height, bool f7, bool show_cursor, float wheel_x,
                         float wheel_y) {
    make_current();
    ImGui_ImplDX12_NewFrame();
    ImGui_ImplWin32_NewFrame();
    auto& io = ImGui::GetIO();
    RECT client{};
    GetClientRect(window, &client);
    const float sx =
        static_cast<float>(width) / std::max(1.0f, static_cast<float>(client.right - client.left));
    const float sy =
        static_cast<float>(height) / std::max(1.0f, static_cast<float>(client.bottom - client.top));
    io.DisplaySize = {static_cast<float>(width), static_cast<float>(height)};
    io.DisplayFramebufferScale = {1, 1};
    POINT p{};
    if (GetCursorPos(&p) && ScreenToClient(window, &p))
        io.AddMousePosEvent(p.x * sx, p.y * sy);
    if (wheel_x != 0.f || wheel_y != 0.f)
        io.AddMouseWheelEvent(wheel_x, wheel_y);
    io.AddKeyEvent(ImGuiKey_F7, f7);
    io.AddMouseButtonEvent(0, (GetAsyncKeyState(VK_LBUTTON) & 0x8000) != 0);
    io.AddMouseButtonEvent(1, (GetAsyncKeyState(VK_RBUTTON) & 0x8000) != 0);
    io.MouseDrawCursor = show_cursor;
    ImGui::NewFrame();
}
HRESULT Dx12::render() {
    ImGui::Render();


    wait();
    check(allocator_->Reset(), "reset allocator");
    check(list_->Reset(allocator_.Get(), nullptr), "reset list");
    UINT index = swap_->GetCurrentBackBufferIndex();
    auto b = transition(back_[index].Get(), D3D12_RESOURCE_STATE_PRESENT, D3D12_RESOURCE_STATE_RENDER_TARGET);
    list_->ResourceBarrier(1, &b);
    auto target = rtv_->GetCPUDescriptorHandleForHeapStart();
    target.ptr += static_cast<SIZE_T>(index) * rtv_stride_;
    const float bg[] = {composition_ ? 0.0f : 0.030f, composition_ ? 0.0f : 0.030f,
                        composition_ ? 0.0f : 0.045f, composition_ ? 0.0f : 1.0f};
    list_->ClearRenderTargetView(target, bg, 0, nullptr);
    list_->OMSetRenderTargets(1, &target, FALSE, nullptr);
    ID3D12DescriptorHeap* heaps[] = {srv_.Get()};
    list_->SetDescriptorHeaps(1, heaps);
    ImGui_ImplDX12_RenderDrawData(ImGui::GetDrawData(), list_.Get());
    b = transition(back_[index].Get(), D3D12_RESOURCE_STATE_RENDER_TARGET, D3D12_RESOURCE_STATE_PRESENT);
    list_->ResourceBarrier(1, &b);
    execute();
    const HRESULT present_result = swap_->Present(1, 0);
    check(present_result, "present");
    return present_result;
}
void Dx12::render_overlay(IDXGISwapChain3* swap) {
    ImGui::Render();
    if (!ImGui::GetDrawData() || ImGui::GetDrawData()->TotalVtxCount == 0)
        return;

    Ptr<ID3D12Resource> target;
    check(swap->GetBuffer(swap->GetCurrentBackBufferIndex(), IID_PPV_ARGS(&target)), "game backbuffer");
    wait();
    check(allocator_->Reset(), "overlay allocator");
    check(list_->Reset(allocator_.Get(), nullptr), "overlay list");
    auto rtv = rtv_->GetCPUDescriptorHandleForHeapStart();
    device_->CreateRenderTargetView(target.Get(), nullptr, rtv);
    auto b = transition(target.Get(), D3D12_RESOURCE_STATE_PRESENT, D3D12_RESOURCE_STATE_RENDER_TARGET);
    list_->ResourceBarrier(1, &b);
    list_->OMSetRenderTargets(1, &rtv, FALSE, nullptr);
    ID3D12DescriptorHeap* heaps[] = {srv_.Get()};
    list_->SetDescriptorHeaps(1, heaps);
    ImGui_ImplDX12_RenderDrawData(ImGui::GetDrawData(), list_.Get());
    b = transition(target.Get(), D3D12_RESOURCE_STATE_RENDER_TARGET, D3D12_RESOURCE_STATE_PRESENT);
    list_->ResourceBarrier(1, &b);
    execute();
    wait();
}
UINT Dx12::alloc() {
    for (UINT i = 1; i < DescriptorCount; i++)
        if (!used_[i]) {
            used_[i] = true;
            return i;
        }
    throw std::runtime_error("texture limit reached");
}
D3D12_CPU_DESCRIPTOR_HANDLE Dx12::cpu(UINT i) const {
    auto h = srv_->GetCPUDescriptorHandleForHeapStart();
    h.ptr += static_cast<SIZE_T>(i) * srv_stride_;
    return h;
}
D3D12_GPU_DESCRIPTOR_HANDLE Dx12::gpu(UINT i) const {
    auto h = srv_->GetGPUDescriptorHandleForHeapStart();
    h.ptr += static_cast<UINT64>(i) * srv_stride_;
    return h;
}
ImTextureID Dx12::image(const std::filesystem::path& root, const std::filesystem::path& relative) {
    if (relative.empty() || relative.is_absolute() || relative.has_root_name())
        throw std::runtime_error("relative asset path required");
    auto base = std::filesystem::canonical(root), file = std::filesystem::canonical(base / relative);
    auto rel = file.lexically_relative(base);
    if (rel.empty() || *rel.begin() == L".." || file.extension() != L".png")
        throw std::runtime_error("only local PNG assets are supported");
    if (auto found = textures_.find(file); found != textures_.end())
        return static_cast<ImTextureID>(gpu(found->second.descriptor).ptr);
    if (textures_.size() >= 32 || std::filesystem::file_size(file) > 16 * 1024 * 1024)
        throw std::runtime_error("asset limit reached");
    Ptr<IWICImagingFactory> wic;
    check(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&wic)),
          "WIC factory");
    Ptr<IWICBitmapDecoder> decoder;
    check(wic->CreateDecoderFromFilename(file.c_str(), nullptr, GENERIC_READ, WICDecodeMetadataCacheOnDemand,
                                         &decoder),
          "open PNG");
    Ptr<IWICBitmapFrameDecode> frame;
    check(decoder->GetFrame(0, &frame), "image frame");
    UINT w = 0, h = 0;
    check(frame->GetSize(&w, &h), "image dimensions");
    if (!w || !h || w > 2048 || h > 2048)
        throw std::runtime_error("image dimensions exceed 2048px");
    Ptr<IWICFormatConverter> converter;
    check(wic->CreateFormatConverter(&converter), "image converter");
    check(converter->Initialize(frame.Get(), GUID_WICPixelFormat32bppRGBA, WICBitmapDitherTypeNone, nullptr,
                                0, WICBitmapPaletteTypeCustom),
          "RGBA conversion");
    std::vector<unsigned char> pixels(static_cast<std::size_t>(w) * h * 4);
    check(converter->CopyPixels(nullptr, w * 4, static_cast<UINT>(pixels.size()), pixels.data()),
          "image pixels");
    D3D12_RESOURCE_DESC td{};
    td.Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE2D;
    td.Width = w;
    td.Height = h;
    td.DepthOrArraySize = 1;
    td.MipLevels = 1;
    td.Format = Format;
    td.SampleDesc.Count = 1;
    auto default_heap = heap(D3D12_HEAP_TYPE_DEFAULT);
    Ptr<ID3D12Resource> texture;
    check(device_->CreateCommittedResource(&default_heap, D3D12_HEAP_FLAG_NONE, &td,
                                           D3D12_RESOURCE_STATE_COPY_DEST, nullptr, IID_PPV_ARGS(&texture)),
          "texture");
    D3D12_PLACED_SUBRESOURCE_FOOTPRINT footprint{};
    UINT64 bytes = 0;
    device_->GetCopyableFootprints(&td, 0, 1, 0, &footprint, nullptr, nullptr, &bytes);
    D3D12_RESOURCE_DESC bd{};
    bd.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;
    bd.Width = bytes;
    bd.Height = 1;
    bd.DepthOrArraySize = 1;
    bd.MipLevels = 1;
    bd.SampleDesc.Count = 1;
    bd.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
    auto upload_heap = heap(D3D12_HEAP_TYPE_UPLOAD);
    Ptr<ID3D12Resource> upload;
    check(device_->CreateCommittedResource(&upload_heap, D3D12_HEAP_FLAG_NONE, &bd,
                                           D3D12_RESOURCE_STATE_GENERIC_READ, nullptr, IID_PPV_ARGS(&upload)),
          "texture upload");
    void* mapped = nullptr;
    D3D12_RANGE no_read{0, 0};
    check(upload->Map(0, &no_read, &mapped), "map texture");
    for (UINT y = 0; y < h; y++)
        std::memcpy(static_cast<unsigned char*>(mapped) + footprint.Offset +
                        static_cast<std::size_t>(y) * footprint.Footprint.RowPitch,
                    pixels.data() + static_cast<std::size_t>(y) * w * 4, w * 4);
    upload->Unmap(0, nullptr);
    wait();
    check(allocator_->Reset(), "reset texture allocator");
    check(list_->Reset(allocator_.Get(), nullptr), "reset texture list");
    D3D12_TEXTURE_COPY_LOCATION dst{};
    dst.pResource = texture.Get();
    dst.Type = D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;
    dst.SubresourceIndex = 0;
    D3D12_TEXTURE_COPY_LOCATION src{};
    src.pResource = upload.Get();
    src.Type = D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT;
    src.PlacedFootprint = footprint;
    list_->CopyTextureRegion(&dst, 0, 0, 0, &src, nullptr);
    auto b =
        transition(texture.Get(), D3D12_RESOURCE_STATE_COPY_DEST, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
    list_->ResourceBarrier(1, &b);
    execute();
    wait();
    UINT slot = alloc();
    D3D12_SHADER_RESOURCE_VIEW_DESC view{};
    view.Format = Format;
    view.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2D;
    view.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
    view.Texture2D.MipLevels = 1;
    device_->CreateShaderResourceView(texture.Get(), &view, cpu(slot));
    textures_.emplace(file, Texture{std::move(texture), slot});
    return static_cast<ImTextureID>(gpu(slot).ptr);
}
Dx12::~Dx12() {
    try {
        wait();
    } catch (...) {
    }
    if (context_)
        make_current();
    if (imgui_dx12_)
        ImGui_ImplDX12_Shutdown();
    if (imgui_win32_)
        ImGui_ImplWin32_Shutdown();
    if (imgui_context_)
        ImGui::DestroyContext(context_);
    if (frame_latency_event_)
        CloseHandle(frame_latency_event_);
    if (event_)
        CloseHandle(event_);
}
}
