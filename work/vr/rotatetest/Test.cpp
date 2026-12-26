#include "../Layout.h"
#include <cstdio>
#include <cstdlib>

namespace {
int checks=0, panel=-1;
const char* scene="setup";
void verify(bool ok,int line,const char* expr){
    ++checks;
    if(!ok){
        std::fprintf(stderr,"FAILED %s panel %d line %d: %s\n",scene,panel,line,expr);
        std::exit(1);
    }
}
#define CHECK(x) verify(bool(x),__LINE__,#x)
constexpr float eps=0.00004f;
constexpr float dt=1.f/90.f;
constexpr V xAxis{1,0,0};
Q twist(float angle){return {0,0,std::sin(angle*.5f),std::cos(angle*.5f)};}
bool near(float a,float b){return std::abs(a-b)<eps;}
bool near(V a,V b){return len(a-b)<eps;}
void orientation(Q a,Q b){
    // Compare directions, so the quaternion sign convention is irrelevant.
    CHECK(near(a.x*a.x+a.y*a.y+a.z*a.z+a.w*a.w,1));
    for(V v:{xAxis,UP,FWD})CHECK(near(rot(a,v),rot(b,v)));
}
void same(Board a,Board b){
    orientation(a.pose.orientation,b.pose.orientation);
    CHECK(near(a.pose.position,b.pose.position));
    CHECK(near(a.h,b.h)&&near(a.w,b.w));
}
V point(Board b,float u,float v){
    return b.pose.position+rot(b.pose.orientation,{(u-.5f)*b.w,(.5f-v)*b.h,0});
}
Layout setup(bool all=false){
    Layout d;
    d.topology(all?std::vector<int>{3,4,0,5,6,7}:std::vector<int>{3,0});
    d.keyboardShown=true;
    d.center({yaw(.83f),{.52f,1.58f,-.44f}});
    return d;
}
struct Held {
    int hand,id;
    Board before;
    Pose ray;
    Hit hit;
    Held(Layout& d,int k,int i,float u=.64f,float v=.33f,bool picked=true):
        hand(k),id(i),before(d.board(i)){
        panel=id;
        V p=point(before,u,v);
        // The hand is deliberately oblique, rolled and off-centre.
        ray.position=p+rot(before.pose.orientation,{.048f,-.065f,.62f});
        ray.orientation=mul(facing(p-ray.position),twist(.31f));
        hit=picked?d.pick(ray):before.pick(ray,id);
        CHECK(hit.panel==id&&hit.valid()&&near(hit.u,u)&&near(hit.v,v));
        CHECK(d.grab(hand,ray,hit));
        CHECK(d.mask(id)==(1<<hand));
        same(d.board(id),before);
    }
    void check(const Layout& d,Pose now,float size=1,float distance=0)const{
        panel=id;
        const Board b=d.board(id);
        const Q delta=mul(now.orientation,inv(ray.orientation));
        orientation(b.pose.orientation,mul(delta,before.pose.orientation));
        CHECK(near(b.w,before.w*size)&&near(b.h,before.h*size));
        const float reach=hit.t+distance;
        const V pivot=now.position+rot(now.orientation,FWD)*reach;
        CHECK(near(point(b,hit.u,hit.v),pivot));
        const auto actual=b.pick(now,id);
        CHECK(actual.valid()&&actual.panel==id);
        CHECK(near(actual.u,hit.u)&&near(actual.v,hit.v)&&near(actual.t,reach));
        CHECK(d.mask(id)==(1<<hand));
    }
    void move(Layout& d,Pose now,float sx=0,float sy=0,float size=1,float distance=0)const{
        d.move(hand,now,sx,sy,dt);
        check(d,now,size,distance);
    }
    void drop(Layout& d)const{
        Board b=d.board(id);
        d.release(hand);CHECK(!d.mask(id));
        d.move(hand,ray,0,-1,dt);
        same(d.board(id),b);
    }
};
void follow(int i){
    scene="grab";
    auto d=setup(true);
    Held h(d,i%2,i);
    CHECK(!d.grab(1-h.hand,h.ray,h.hit));
    h.move(d,h.ray);
    scene="roll around the controller ray";
    Pose roll{mul(h.ray.orientation,twist(.41f)),h.ray.position};
    CHECK(near(rot(roll.orientation,FWD),rot(h.ray.orientation,FWD)));
    h.move(d,roll);
    CHECK(!near(d.board(i).pose.position,h.before.pose.position));
    scene="pitch";
    h.move(d,{mul(pitch(-.23f),h.ray.orientation),h.ray.position});
    scene="yaw";
    h.move(d,{mul(yaw(.28f),h.ray.orientation),h.ray.position});
    scene="translation without forced facing";
    Pose shifted{h.ray.orientation,h.ray.position+V{.06f,.03f,-.05f}};
    h.move(d,shifted);
    scene="compound rotation and repeated hold";
    Pose mixed{mul(mul(yaw(-.29f),pitch(.18f)),roll.orientation),shifted.position};
    for(int f=0;f<32;++f)h.move(d,mixed);
    scene="return to original ray";
    h.move(d,h.ray);
    same(d.board(i),h.before);
    scene="resize and change distance while turning";
    float size=1,dist=0;
    for(int n=0;n<12;++n){
        mixed.orientation=mul(twist(.01f),mixed.orientation);
        size*=std::exp(dt*.86f);h.move(d,mixed,1,0,size,dist);
        dist+=dt*1.4f;h.move(d,mixed,0,1,size,dist);
    }
    size*=std::exp(-dt*.86f);h.move(d,roll,-1,0,size,dist);
    dist-=dt*1.4f;h.move(d,shifted,0,-1,size,dist);
    h.move(d,mixed,0,0,size,dist);
    scene="release and re-grab a previously rotated board";
    h.drop(d);
    Held other(d,1-h.hand,i,.39f,.72f,false);
    other.move(d,other.ray);
    other.move(d,{mul(pitch(.16f),other.ray.orientation),other.ray.position});
    other.drop(d);
}
void hands(){
    scene="independent hands";
    auto d=setup();
    Held a(d,0,3,.37f,.6f), b(d,1,1,.73f,.26f);
    Pose l{mul(yaw(-.34f),a.ray.orientation),a.ray.position+V{.025f,.08f,.01f}};
    Pose r{mul(b.ray.orientation,twist(.53f)),b.ray.position+V{-.06f,.02f,-.06f}};
    a.move(d,l);b.check(d,b.ray);
    b.move(d,r);a.check(d,l);
    a.drop(d);b.check(d,r);
    Board parked=d.board(a.id);
    b.move(d,b.ray);b.drop(d);same(d.board(a.id),parked);
}
void persist(){
    scene="rotated save and reload";
    auto d=setup();
    const int list[]={0,1,2,3,KeyPanel};
    for(int i:list){
        Held h(d,i%2,i,.42f,.64f,false);
        Pose p{mul(mul(pitch(.22f),twist(-.32f)),h.ray.orientation),h.ray.position};
        h.move(d,p,1,0,std::exp(dt*.86f));h.drop(d);
    }
    const fs::path path="rotated-roundtrip.tmp";
    CHECK(d.save(path));
    auto copy=setup();
    CHECK(copy.load(path));CHECK(copy.order==d.order);
    for(int i:list){panel=i;same(copy.board(i),d.board(i));}
    scene="recenter rotated layout at a different anchor";
    copy.center({yaw(-.79f),{-.07f,1.5f,.11f}});
    auto transform=mul(copy.anchor.orientation,inv(d.anchor.orientation));
    for(int i:list){
        panel=i;
        auto b=d.board(i);
        b.pose.orientation=mul(transform,b.pose.orientation);
        b.pose.position=copy.anchor.position+rot(transform,b.pose.position-d.anchor.position);
        same(copy.board(i),b);
    }
    scene="reset clears grips and rotation";
    Held left(d,0,KeyPanel,.45f,.37f,false),right(d,1,2,.55f,.6f,false);
    d.reset();
    auto clean=setup();
    for(int i:list){panel=i;CHECK(!d.mask(i));same(d.board(i),clean.board(i));}
    fs::remove(path);
}
void oldLayout(){
    scene="legacy QDesk4";
    const fs::path path="rotated-legacy-v4.tmp";
    std::ofstream(path)<<"QDesk4 0 4\n3 0 1 2\n"
        "0.16 -0.12 -1.82 0.92\n1.22 0.17 -1.45 1.05\n0.08 -0.8 -1.42 0.25\n"
        "-1.4 0.14 -1.14 0.94\nKeyboard -0.09 -0.97 -0.96 0.51\n";
    auto d=setup();
    // A v4 load must also replace any non-default orientation already present.
    for(int i:{0,1,2,3,KeyPanel}){
        Held h(d,i%2,i,.43f,.44f,false);
        h.move(d,{mul(twist(.31f),h.ray.orientation),h.ray.position});h.drop(d);
    }
    CHECK(d.load(path));
    auto legacy=[&](int i,V c,float h){
        panel=i;
        Board b=d.board(i);
        CHECK(near(b.pose.position,d.anchor.position+rot(d.anchor.orientation,c)));
        CHECK(near(b.h,h));
        orientation(b.pose.orientation,mul(d.anchor.orientation,facing(c)));
    };
    legacy(0,{.16f,-.12f,-1.82f},.92f);
    legacy(1,{1.22f,.17f,-1.45f},1.05f);
    legacy(2,{.08f,-.8f,-1.42f},.25f);
    legacy(3,{-1.4f,.14f,-1.14f},.94f);
    legacy(KeyPanel,{-.09f,-.97f,-.96f},.51f);
    fs::remove(path);
}
}
int main(){
    for(int i=0;i<MaxPanels;++i)follow(i);
    follow(KeyPanel);
    hands();persist();oldLayout();
    std::printf("PASS %d checks across %d panels: orientation, grip UV, distance, scale, hands, release, persistence, v4, reset\n",checks,MaxPanels+1);
}
