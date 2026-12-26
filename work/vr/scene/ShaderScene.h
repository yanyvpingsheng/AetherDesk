#pragma once

namespace qscene {
inline constexpr char backdropCode[]=R"HLSL(
cbuffer Scene:register(b0){
    float4 orientation;
    float4 eye;                  // seat-relative xyz, animation time
    float4 lens;                 // asymmetric projection, scale and offset
    float4 vp;                   // reciprocal size, sRGB flag, seed offset
    uint4 mode;                  // sky, weather, city density, seed
    float4 film;                  // exposure, contrast, saturation, fog
    float4 tint;                  // red, green, blue, emissive strength
    float4 optics;                // key light, reflection, texture blend, repeats/metre
    float4 shadow;                // inv radius, metres per shadow texel
};
Texture2D<float4> grain : register(t0);
Texture2D<float4> ridges : register(t1);
Texture2D<float4> mirror : register(t2);
Texture2D<float4> diffuse : register(t3);
Texture2D<float> lightDepth : register(t4);
SamplerState wrapNoise : register(s0);
SamplerState clampEdge : register(s1);
SamplerState materialFilter : register(s2);
SamplerComparisonState compareDepth : register(s3);
float3 rotate(float4 q,float3 p){
    float3 a=2.*cross(q.xyz,p);
    return p+q.w*a+cross(q.xyz,a);
}
float3 camera(float3 p){
    return rotate(orientation*float4(-1,-1,-1,1),p-eye.xyz);
}
float4 project(float3 p){
    // Reversed float depth maintains separation on distant facades.
    const float n=.035,f=260.;
    float z=-p.z;
    return float4(p.xy*lens.xy+z*lens.zw,n*(f-z)/(f-n),z);
}
float3 outRGB(float3 c){
    float l=dot(c,float3(.2126,.7152,.0722));
    c=lerp(l.xxx,c,film.z)*film.x*tint.rgb;
    c=(c-.5)*film.y+.5;
    c=saturate(c);
    if(vp.z<.5)return c;
    // Approximate the sRGB EOTF to <0.002 in linear space, no per-channel pow.
    return max(c/12.92,c*(c*(c*.305306011+.682171111)+.012522878));
}
float3 source(){
    if(mode.x==1)return normalize(float3(.52,.54,-.88));
    if(mode.x==2)return normalize(float3(.50,.18,-.88));
    return normalize(float3(-.43,.42,-.91));
}
float3 haze(){
    return mode.x==1?float3(.79,.89,.96):mode.x==2?float3(1,.656,.51):
           mode.x==3?float3(.205,.315,.475):float3(.08,.16,.245);
}
struct Projection{float4 pos:SV_POSITION;float3 ray:TEXCOORD;};
Projection skyVS(uint id:SV_VertexID){
    Projection o;
    float2 ndc=float2((id<<1)&2,id&2)*float2(2,-2)+float2(-1,1);
    o.pos=float4(ndc,0,1);
    o.ray=rotate(orientation,float3((ndc-lens.zw)/lens.xy,-1));
    return o;
}
float4 noise(float2 p){return grain.SampleLevel(wrapNoise,p,0);}
float3 stars(float3 p){
    // A thin spherical slice through a 3D star field avoids longitude seams.
    float3 cell=floor(p);
    float3 rnd=frac(cell*float3(.1031,.1030,.0973));
    rnd+=dot(rnd,rnd.yxz+33.33);
    rnd=frac((rnd.xxy+rnd.yxx)*rnd.zyx);
    float3 d=frac(p)-.22-.56*rnd;
    float val=frac(dot(rnd,float3(23.2,45.6,12.1)));
    float k=dot(d,d);
    float intensity=saturate(1-k*(42.-24.*val))*smoothstep(.55,.985,val);
    return lerp(float3(.66,.8,1.),float3(1.,.89,.73),rnd.x)*
           (intensity*intensity+.16*intensity);
}
float cloudField(float2 uv){
    float2 a=noise(uv).rg;
    uv+=.0018*(a-.5);
    float2 b=noise(uv*2.18).rg;
    float2 c=noise(uv*5.21).rg;
    float2 d=noise(uv*12.73).rg;
    return dot(float4(a.x,b.x,c.x,d.x),float4(.493,.259,.147,.067))+.034*d.y;
}
float3 atmosphere(float3 d,float3 sun,float h,float spread){
    bool day=mode.x==1,dusk=mode.x==2;
    float3 base=haze();
    float3 high=day?float3(.125,.374,.734):dusk?float3(.115,.108,.31):float3(.009,.023,.081);
    float3 mid=day?float3(.273,.635,.94):dusk?float3(.638,.322,.508):float3(.043,.087,.205);
    float3 c=lerp(base,mid,1-exp2(-5.9*h));
    c=lerp(c,high,smoothstep(.09,.96,h));
    float3 light=day?float3(1,.975,.899):dusk?float3(1,.57,.27):float3(.68,.86,1);
    float r=day?.025:dusk?.043:.033;
    if(dusk){
        c+=float3(.22,.036,-.035)*exp2(-9*h);
        c+=float3(.135,.06,.0)*exp2(-7*spread);
    }
    if(!day&&!dusk){
        float band=dot(d,normalize(float3(.35,-.75,-.5)));
        float grainy=cloudField(float2(d.x-.5*d.z,d.y+.4*d.x)*.013+vp.w);
        float nebula=exp2(-39.*band*band)*smoothstep(.15,.85,grainy);
        c+=nebula*float3(.115,.080,.154);
        c+=(stars(d*88.+vp.w*127.)+.55*stars(d*157.))*smoothstep(.0,.34,h);
    }
    float glare=exp2(-8.*spread)*.18+exp2(-72.*spread)*.10+exp2(-415.*spread)*.19;
    c+=light*glare*(day?1.16:dusk?1.:.67)*optics.x;
    float disk=1.-smoothstep(r-.001,r+.001,sqrt(spread));
    float3 surface=day?float3(1,1,.985):float3(1,.985,.72);
    if(!day&&!dusk){
        float2 m=(d.xy-sun.xy)*.24;
        float crater=.6*noise(m).x+.4*noise(m*2.9).y;
        surface=lerp(float3(.57,.73,.92),float3(.99,1,1),smoothstep(.1,.79,crater));
    }
    c=lerp(c,surface*optics.x,disk);
    // Two wind layers. The small offset samples the sun-facing edge of clouds.
    float2 uv=d.xz*(.0101/(h+.092))+float2(vp.w+eye.w*.00018,.48);
    float a=cloudField(uv);
    float back=noise(uv-.0019*sun.xz).r;
    float edge=saturate((a-back)*1.55+.44);
    float cover=smoothstep(.435,.699,a);
    float veil=noise(uv*float2(.97,3.3)+eye.w*.0001).g;
    float3 shadow=day?float3(.675,.77,.87):dusk?float3(.35,.235,.42):float3(.071,.094,.182);
    float3 rim=day?float3(1,.993,.967):dusk?float3(1,.497,.304):float3(.202,.276,.408);
    float3 cloud=lerp(shadow,rim,saturate(.19+.71*edge+.36*exp2(-5.*spread)-.21*cover));
    cloud+=light*(.19*exp2(-28.*spread)+.05*veil);
    c=lerp(c,cloud,(.86*cover+.09*veil)*smoothstep(.035,.172,h)*(day?.89:dusk?.96:.38));
    return c;
}
float3 skyline(float3 c,float3 d,float h,float spread){
    // Three continuous rings, precomputed from different ridge spectra.
    float az=atan2(d.x,-d.z)*.159154943+.5;
    float4 bands=ridges.SampleLevel(wrapNoise,float2(az,.5),0);
    float3 heights=bands.rgb*.25;
    float3 behind=haze();
    float3 base=mode.x==1?float3(.215,.37,.466):mode.x==2?float3(.18,.116,.244):float3(.025,.044,.108);
    float3 light=mode.x==1?float3(.98,.977,.943):mode.x==2?float3(1,.60,.425):float3(.44,.574,.717);
    float2 terrain=float2(az*1.9+h*.56,h*.39);
    float2 detail=noise(terrain).rg;
    float rock=.45*detail.x+.27*detail.y+.28*bands.a;
    float3 ridge=lerp(base,behind,.63)+.09*(rock-.5);
    float snow=smoothstep(.098,.142,h-.053*detail.x+.039*detail.y);
    ridge=lerp(ridge,light,snow*(mode.x==3?.17:.68)*(.55+.45*rock));
    ridge+=light*exp2(-39.*spread)*.27;
    float3 cover=smoothstep(h-.00085,h+.00085,heights);
    c=lerp(c,ridge,cover.r);
    ridge=lerp(base,behind,.36)+(.055*rock-.028);
    c=lerp(c,ridge,cover.g);
    ridge=lerp(base,behind,.085)+(.047*rock-.025);
    c=lerp(c,ridge,cover.b);
    return lerp(c,behind,saturate(film.w*.35*exp2(-65.*h)));
}
float4 skyPS(Projection i):SV_TARGET{
    float3 d=normalize(i.ray),sun=source();
    bool water=d.y<0;
    float2 ripple=0;
    if(water){
        float reach=(eye.y+1.65)/max(.006,-d.y);
        float2 p=(eye.xz+reach*d.xz)*float2(.010,.029);
        float t=eye.w*.007;
        float2 choppy=noise(p+float2(.41*t,-t)).rg-.5;
        float2 wave=noise(p*.47+float2(-t,-.21*t)).gr-.5;
        ripple=(choppy*.62+wave*.38)*smoothstep(.013,.138,-d.y);
        d.y=abs(d.y);
        d=normalize(d+float3(ripple.x*.047,ripple.y*.059,0.));
    }
    float h=max(d.y,.001);
    float spread=dot(d-sun,d-sun);
    float3 c=atmosphere(d,sun,h,spread);
    if(h<.252)c=skyline(c,d,h,spread);
    if(water){
        if(mode.z!=0){
            float4 reflected=mirror.SampleLevel(clampEdge,i.pos.xy*vp.xy+ripple*float2(.011,.024),0);
            c=c*(1.-reflected.a)+reflected.rgb;
        }
        float3 depth=mode.x==1?float3(.044,.26,.344):mode.x==2?float3(.096,.092,.205):float3(.006,.035,.086);
        float f=.20+.63*exp2(-5.3*h);
        c=lerp(depth,c,saturate(f*optics.y));
        float3 glint=mode.x==1?float3(.93,.985,1.):mode.x==2?float3(1.,.51,.19):float3(.36,.58,.81);
        float2 v=d.xz-sun.xz;
        float lobe=exp2(-155.*dot(v,v)-3.*h);
        c+=glint*lobe*optics.x*optics.y*(.16+1.35*smoothstep(.12,.39,ripple.y)*saturate(.5+1.4*ripple.x));
        c+=ripple.x*.029;
    }
    if(mode.y==1)c=lerp(c,float3(.368,.45,.528),mode.x==3?.09:.23);
    if(mode.y==2)c=lerp(c,float3(.745,.835,.92),mode.x==3?.065:.13);
    // A stationary fine dither keeps low-luminance gradients smooth.
    float grainy=frac(52.982*frac(dot(i.pos.xy,float2(.06711056,.00583715))))-.5;
    return float4(outRGB(c+grainy*.0034),1);
}

struct Building {float3 p:POSITION;float3 n:NORMAL;float3 c:COLOR;float glow:TEXCOORD;};
float3 projectSun(float3 p){
    float3 sun=source(),axis=normalize(cross(sun,float3(0,1,0)));
    float3 v=p*shadow.x;
    return float3(dot(v,axis),dot(v,cross(axis,sun)),.5+.49*dot(v,sun));
}
float4 shadowVS(Building b):SV_POSITION{return float4(projectSun(b.p),1);}
struct Surface {
    float4 pos:SV_POSITION;float4 rgb:COLOR;float3 world:TEXCOORD0;float3 normal:TEXCOORD1;
    float4 shade:TEXCOORD2;float waterline:SV_ClipDistance0;
};
Surface shade(Building b,bool reflected){
    Surface o;
    float3 p=b.p,n=b.n;
    o.waterline=mode.x?p.y+1.65:1.;
    if(reflected)p.y=-3.30-p.y;
    o.pos=project(camera(p));
    float light=saturate(dot(n,source()))*optics.x;
    float sky=.5+.5*n.y;
    float3 lit;
    if(mode.x==1)lit=b.c*(float3(.586,.661,.747)+sky*.13+light*float3(.44,.382,.313));
    else if(mode.x==2)lit=b.c*(float3(.386,.317,.459)+sky*.144+light*float3(.635,.323,.157));
    else lit=b.c*(float3(.13,.169,.253)+sky*.066+light*float3(.119,.151,.193));
    float3 color=lerp(lit,b.c*tint.w,saturate(b.glow));
    float hazeAmount=film.w*(mode.y==1?.0105:mode.y==2?.0088:mode.x==3?.0032:.0041);
    float fog=1.-exp2(-hazeAmount*max(0.,length(b.p-eye.xyz)-3.));
    o.rgb=float4(lerp(color,haze(),fog*(1.-.45*b.glow)),1.-saturate(b.glow));
    o.world=b.p;o.normal=n;
    float3 lightSpace=projectSun(b.p+n*shadow.y*1.16);
    o.shade=float4(.5+lightSpace.xy*float2(.5,-.5),lightSpace.z+.000095,
                   saturate(light+.043)*(.53-.11*fog));
    return o;
}
Surface buildingVS(Building v){return shade(v,false);}
Surface reflectionVS(Building v){return shade(v,true);}
float3 projected(Surface i){
    float3 color=i.rgb.xyz;
    if(mode.x){
        float lit=lightDepth.SampleCmpLevelZero(compareDepth,i.shade.xy,i.shade.z);
        color*=1.-(1.-lit)*i.shade.w*i.rgb.w;
    }
    if(optics.z>0.){
        float3 p=i.world*optics.w;
        float3 dx=ddx(p),dy=ddy(p);
        float3 a=abs(i.normal);a*=a;a*=a;a*=a;
        a/=max(dot(a,float3(1,1,1)),.00001);
        float4 t=0;
        [branch]if(a.x>.001)t+=a.x*diffuse.SampleGrad(materialFilter,float2(p.z,-p.y),float2(dx.z,-dx.y),float2(dy.z,-dy.y));
        [branch]if(a.y>.001)t+=a.y*diffuse.SampleGrad(materialFilter,p.xz,dx.xz,dy.xz);
        [branch]if(a.z>.001)t+=a.z*diffuse.SampleGrad(materialFilter,float2(p.x,-p.y),float2(dx.x,-dx.y),float2(dy.x,-dy.y));
        color*=lerp(float3(1,1,1),2.*t.rgb,saturate(t.a*optics.z*i.rgb.a));
    }
    return color;
}
float4 buildingPS(Surface i):SV_TARGET{return float4(outRGB(projected(i)),1);}
float4 reflectionPS(Surface i):SV_TARGET{return float4(projected(i),1);}

struct Drop{float4 pos:SV_POSITION;float2 uv:TEXCOORD0;float fade:TEXCOORD1;};
float random01(uint n){
    n^=n>>16;n*=0x7feb352du;n^=n>>15;n*=0x846ca68bu;n^=n>>16;
    return (n>>8)*.000000059604645;
}
Drop dropsVS(uint corner:SV_VertexID,uint id:SV_InstanceID){
    bool snow=mode.y==2;
    uint seed=id*13+mode.w;
    float4 r=float4(random01(seed),random01(seed+1),random01(seed+2),random01(seed+3));
    float fall=snow?.56+r.w*.46:6.8+r.w*2.4;
    float span=10.8;
    float height=frac(r.y-eye.w*(fall/span))*span;
    float3 p=float3((r.x-.5)*22.,height-1.65,(r.z-.5)*22.);
    float wind=sin(eye.w*.74+r.z*43.);
    p.x+=(4.-height)*(snow?.25:.142)+wind*(snow?.343:.052);
    p.z+=snow?.29*sin(eye.w*.6+r.x*28.):.021*height;
    float3 v=camera(p);
    float dist=length(v);
    float pixelWidth=max(-v.z,.05)*vp.y/lens.y;
    float2 uv=float2(corner&1,corner>>1)*2.-1.;
    if(snow){
        float halfWidth=.008+.011*r.w;
        v.xy+=uv*max(halfWidth,1.8*pixelWidth);
    }else{
        float3 axis=rotate(orientation*float4(-1,-1,-1,1),float3(-.142,1,.021));
        float2 side=normalize(float2(axis.y,-axis.x)+.00001);
        v+=uv.y*axis*(.061+.028*r.w);
        v.xy+=uv.x*side*max(.0022,1.32*pixelWidth);
    }
    Drop o;
    o.pos=project(v);o.uv=uv;
    o.fade=smoothstep(.035,.39,height)*smoothstep(1.05,2.35,dist)*
           (1.-smoothstep(7.,11.,dist))*(.32+.56*r.y);
    return o;
}
float4 dropsPS(Drop i):SV_TARGET{
    bool snow=mode.y==2;
    float v=dot(i.uv,i.uv);
    float alpha=snow?(.41*(1-smoothstep(.12,.97,v))+.59*(1-smoothstep(.02,.44,v))):
         .51*(1.-abs(i.uv.x))*(1.-i.uv.y*i.uv.y);
    return float4(outRGB(snow?float3(.952,.979,1.):float3(.758,.871,.981)),i.fade*alpha);
}
)HLSL";
}
