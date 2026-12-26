#pragma once
#include <windows.h>
#include <d3d11.h>
#include <memory>
#include <string>

// One source, owned and polled by the renderer's MTA thread. A new start
// replaces the previous source. Destruction must precede apartment teardown.
class Capture {
public:
    Capture();
    ~Capture();
    Capture(const Capture&) = delete;
    Capture& operator=(const Capture&) = delete;
    Capture(Capture&&) noexcept;
    Capture& operator=(Capture&&) noexcept;

    bool startWindow(ID3D11Device* device, HWND window);
    bool startMonitor(ID3D11Device* device, HMONITOR monitor);
    // Borrowed BGRA8_UNORM SRV with desktop-encoded values. Returns nullptr
    // before the first frame or on close, otherwise retains the last image.
    ID3D11ShaderResourceView* update();
    int width() const;
    int height() const;
    bool closed() const;
    std::string error() const;

private:
    struct State;
    std::unique_ptr<State> state_;
    bool start(ID3D11Device*, HWND, HMONITOR);
};
