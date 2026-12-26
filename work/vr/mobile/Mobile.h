#pragma once
#include <d3d11.h>
#include <memory>
#include <string>

// Render-thread API. update() returns a borrowed BGRA view for the newest
// decoded phone frame, or null while disconnected / changing orientation.
class Mobile final {
public:
    Mobile();
    ~Mobile();
    Mobile(const Mobile&)=delete;
    Mobile& operator=(const Mobile&)=delete;
    void start(ID3D11Device*,const std::wstring& outputs);
    ID3D11ShaderResourceView* update();
    int width()const;
    int height()const;
    bool down(float u,float v);
    void move(float u,float v);
    void up();
    void cancel();
    void scroll(float u,float v,int delta);
    std::string error()const;
private:
    struct State;
    std::unique_ptr<State> state;
};
