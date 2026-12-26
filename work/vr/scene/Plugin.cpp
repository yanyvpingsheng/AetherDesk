#ifndef DESK_FEATURE_DLL
#error The scene lives in the hot feature package.
#endif
#include "../Session.h"
#include "Api.h"
#include "City.h"
#include "Obj.h"
#include "Renderer.h"
namespace qscene {
struct Stage {
    Options settings;
    Renderer renderer;
};
static int prepare(const Source& source,void** result) noexcept{
    *result=nullptr;
    try{
        if(!source.options.enabled())return 0;
        Mesh scene;
        buildCity(scene,source.options);
        if(source.options.model&&!importObj(scene,source.obj,source.options))return 1;
        auto stage=std::make_unique<Stage>();
        stage->settings=source.options;
        stage->renderer.init(source.device);
        stage->renderer.material(source.look,source.rgba,source.textureW,source.textureH);
        stage->renderer.upload(scene);
        *result=stage.release();return 0;
    }catch(...){return 2;}
}
// The frame hook can update simulation once, independently of the eye count.
static bool frame(void*,const Frame&) noexcept{return true;}
static bool draw(void* state,const Eye& eye) noexcept{
    try{
        auto& s=*static_cast<Stage*>(state);
        s.renderer.draw(eye.target,eye.w,eye.h,eye.view,s.settings,eye.seconds);
        return true;
    }catch(...){return false;}
}
static void destroy(void* state) noexcept{delete static_cast<Stage*>(state);}
static const Api api{prepare,frame,draw,destroy};
}
extern "C" __declspec(dllexport) const qscene::Api* __cdecl QuestSceneV1(uint32_t magic,size_t bytes) noexcept{
    return magic==qscene::apiId&&bytes==sizeof(qscene::Api)?&qscene::api:nullptr;
}
