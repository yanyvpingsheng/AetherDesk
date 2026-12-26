#include "Capture.h"
#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Graphics.h>
#include <winrt/Windows.Graphics.DirectX.h>
#include <winrt/Windows.Graphics.DirectX.Direct3D11.h>
#include <winrt/Windows.Graphics.Capture.h>
#include <windows.graphics.capture.interop.h>
#include <windows.graphics.directx.direct3d11.interop.h>
#include <atomic>
#include <cstdio>
#include <utility>

#pragma comment(lib, "windowsapp.lib")
#pragma comment(lib, "d3d11.lib")

namespace {
namespace wgc = winrt::Windows::Graphics::Capture;
namespace wdx = winrt::Windows::Graphics::DirectX;
using Size = winrt::Windows::Graphics::SizeInt32;
using Access = ::Windows::Graphics::DirectX::Direct3D11::IDirect3DDxgiInterfaceAccess;
constexpr auto captureFormat = wdx::DirectXPixelFormat::B8G8R8A8UIntNormalized;
constexpr int buffers = 2;

std::string describe(const char* operation, const winrt::hresult_error& error) {
    char code[16]{};
    std::snprintf(code, sizeof(code), "0x%08X", static_cast<unsigned>(error.code().value));
    return std::string(operation) + " " + code + " " + winrt::to_string(error.message());
}
}

struct Capture::State {
    winrt::com_ptr<ID3D11Device> device;
    winrt::com_ptr<ID3D11DeviceContext> context;
    wdx::Direct3D11::IDirect3DDevice bridge{nullptr};
    wgc::GraphicsCaptureItem item{nullptr};
    wgc::Direct3D11CaptureFramePool pool{nullptr};
    wgc::GraphicsCaptureSession session{nullptr};
    winrt::event_token closedToken{};
    bool subscribed = false;
    std::shared_ptr<std::atomic_bool> ended = std::make_shared<std::atomic_bool>(false);
    std::string failure;
    Size extent{}, image{};
    winrt::com_ptr<ID3D11Texture2D> texture;
    winrt::com_ptr<ID3D11ShaderResourceView> view;

    ~State() { stop(); }
    void stop() noexcept {
        ended->store(true);
        if (subscribed) {
            item.Closed(closedToken);
            subscribed = false;
        }
        try { if (session) session.Close(); } catch (...) {}
        try { if (pool) pool.Close(); } catch (...) {}
        session = nullptr;
        pool = nullptr;
        item = nullptr;
        texture = nullptr;
        view = nullptr;
        image = {};
    }

    void open(ID3D11Device* d, HWND window, HMONITOR monitor) {
        if (!d || (!window && !monitor)) throw winrt::hresult_invalid_argument();
        if (!wgc::GraphicsCaptureSession::IsSupported())
            throw winrt::hresult_error(E_NOTIMPL, L"Windows Graphics Capture unavailable");
        device.copy_from(d);
        device->GetImmediateContext(context.put());
        winrt::com_ptr<::IInspectable> inspectable;
        winrt::check_hresult(CreateDirect3D11DeviceFromDXGIDevice(
            device.as<IDXGIDevice>().get(), inspectable.put()));
        bridge = inspectable.as<wdx::Direct3D11::IDirect3DDevice>();

        auto factory = winrt::get_activation_factory<wgc::GraphicsCaptureItem, IGraphicsCaptureItemInterop>();
        const auto iid = winrt::guid_of<wgc::IGraphicsCaptureItem>();
        if (window)
            winrt::check_hresult(factory->CreateForWindow(window, iid, winrt::put_abi(item)));
        else
            winrt::check_hresult(factory->CreateForMonitor(monitor, iid, winrt::put_abi(item)));
        // The callback can race a restart. It only touches its own generation.
        closedToken = item.Closed([flag = ended](const auto&, const auto&) noexcept {
            flag->store(true);
        });
        subscribed = true;
        extent = item.Size();
        if (extent.Width <= 0 || extent.Height <= 0)
            throw winrt::hresult_error(E_INVALIDARG, L"Empty capture target");
        pool = wgc::Direct3D11CaptureFramePool::CreateFreeThreaded(bridge, captureFormat, buffers, extent);
        session = pool.CreateCaptureSession(item);
        if (auto cursor = session.try_as<wgc::IGraphicsCaptureSession2>())
            cursor.IsCursorCaptureEnabled(monitor != nullptr);
        session.StartCapture();
    }

    void copy(const wgc::Direct3D11CaptureFrame& frame, Size size) {
        winrt::com_ptr<ID3D11Texture2D> source;
        auto access = frame.Surface().as<Access>();
        winrt::check_hresult(access->GetInterface(__uuidof(ID3D11Texture2D), source.put_void()));
        D3D11_TEXTURE2D_DESC desc{};
        source->GetDesc(&desc);
        // The first frame after expansion may still have the old allocation.
        if (UINT(size.Width) > desc.Width || UINT(size.Height) > desc.Height) return;
        if (!texture || image.Width != size.Width || image.Height != size.Height) {
            D3D11_TEXTURE2D_DESC target{};
            target.Width = UINT(size.Width);
            target.Height = UINT(size.Height);
            target.MipLevels = 1;
            target.ArraySize = 1;
            target.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
            target.SampleDesc.Count = 1;
            target.Usage = D3D11_USAGE_DEFAULT;
            target.BindFlags = D3D11_BIND_SHADER_RESOURCE;
            winrt::com_ptr<ID3D11Texture2D> next;
            winrt::com_ptr<ID3D11ShaderResourceView> nextView;
            winrt::check_hresult(device->CreateTexture2D(&target, nullptr, next.put()));
            winrt::check_hresult(device->CreateShaderResourceView(next.get(), nullptr, nextView.put()));
            texture = std::move(next);
            view = std::move(nextView);
            image = size;
        }
        const D3D11_BOX box{0, 0, 0, UINT(size.Width), UINT(size.Height), 1};
        context->CopySubresourceRegion(texture.get(), 0, 0, 0, 0, source.get(), 0, &box);
    }

    void poll() {
        auto frame = pool.TryGetNextFrame();
        if (!frame) return;
        // Prefer the freshest frame while bounding work even for fast displays.
        for (int i = 1; i < buffers; ++i) {
            auto newer = pool.TryGetNextFrame();
            if (!newer) break;
            frame.Close();
            frame = std::move(newer);
        }
        Size size = frame.ContentSize();
        const bool valid = size.Width > 0 && size.Height > 0;
        if (valid) copy(frame, size);
        frame.Close();
        frame = nullptr;
        if (valid && (extent.Width != size.Width || extent.Height != size.Height)) {
            pool.Recreate(bridge, captureFormat, buffers, size);
            extent = size;
        }
    }
};

Capture::Capture() = default;
Capture::~Capture() = default;
Capture::Capture(Capture&&) noexcept = default;
Capture& Capture::operator=(Capture&&) noexcept = default;

bool Capture::start(ID3D11Device* device, HWND window, HMONITOR monitor) {
    state_ = std::make_unique<State>();
    try {
        state_->open(device, window, monitor);
        if (!closed()) return true;
        state_->failure = "Capture source closed during initialization";
    } catch (const winrt::hresult_error& e) {
        state_->failure = describe("Capture start", e);
    } catch (const std::exception& e) {
        state_->failure = e.what();
    }
    state_->stop();
    return false;
}
bool Capture::startWindow(ID3D11Device* device, HWND window) {
    return start(device, window, nullptr);
}
bool Capture::startMonitor(ID3D11Device* device, HMONITOR monitor) {
    return start(device, nullptr, monitor);
}
ID3D11ShaderResourceView* Capture::update() {
    if (!state_) return nullptr;
    try {
        if (!closed()) state_->poll();
        if (!closed()) return state_->view.get();
    } catch (const winrt::hresult_error& e) {
        state_->failure = describe("Capture update", e);
    } catch (const std::exception& e) {
        state_->failure = e.what();
    }
    if (state_->item) state_->stop();
    return nullptr;
}
int Capture::width() const { return state_ ? state_->image.Width : 0; }
int Capture::height() const { return state_ ? state_->image.Height : 0; }
bool Capture::closed() const { return !state_ || state_->ended->load(); }
std::string Capture::error() const {
    if (!state_) return {};
    if (!state_->failure.empty()) return state_->failure;
    return closed() ? "Capture source closed" : "";
}
