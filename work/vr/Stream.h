#pragma once
#include <d3d11.h>
#include <memory>
#include <string>

// All public methods on the render thread. The only blocking join is destruction.
// start() takes an absolute outputs directory and the leased Android overlay ID.
// update() returns a borrowed view, always 480x768 DXGI_FORMAT_B8G8R8A8_UNORM.
// nullptr until the first real video frame, after stop, or when closed.
class Stream final {
public:
    Stream();
    ~Stream();
    Stream(const Stream&) = delete;
    Stream& operator=(const Stream&) = delete;
    void start(ID3D11Device*, const std::wstring& outputs, int displayId);
    void stop();
    ID3D11ShaderResourceView* update();
    int width() const;
    int height() const;
    std::string error() const;
    bool closed() const;
private:
    struct State;
    std::unique_ptr<State> state;
};
