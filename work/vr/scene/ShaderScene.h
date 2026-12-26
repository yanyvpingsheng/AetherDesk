#pragma once

namespace qscene {
inline constexpr char backdropCode[]=R"HLSL(
cbuffer Scene:register(b0){
    float4 orientation;
    float4 eye;                  // seat-relative xyz, animation time
    float4 lens;                 // asymmetric projection, scale and offset
    float4 vp;                   // reciprocal size, sRGB flag, seed offset
    uint4 mode;                  // sky, weather, theme, seed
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
    if(mode.z==12)return float3(.026,.218,.40);
    if(mode.z==11)return mode.x==1?float3(.70,.895,1.):float3(.64,.463,.674);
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
    if(mode.z==8&&!day&&!dusk){
        // Two folded curtains follow world directions, never the eye buffer.
        float angle=atan2(d.x,-d.z),t=.061*eye.w;
        [unroll]for(int i=0;i<2;i++){
            float a=angle+.23*i;
            float fold=sin(4.*a+t)+.43*sin(9.*a-t*1.33)+.17*sin(19.*a+t*1.75);
            float v=h-.24-.153*i-.088*fold;
            float streak=.67+.24*sin(153.*a+4.*fold+.65*t)+.09*sin(327.*a-t);
            float energy=smoothstep(-.03,.035,v)*exp2(-14.*max(0.,v))*streak+.20*exp2(-28.*abs(v));
            c+=lerp(float3(.035,.89,.63),float3(.56,.098,.85),saturate(5.*v+.25*i))*energy;
        }
    }
    if(mode.z>=9&&mode.z<=11){
        float lobes=smoothstep(.473,.496,a)*smoothstep(.085,.23,h);
        float hard=step(.544,a)*.15+step(.66,a)*.08;
        float3 paint=day?lerp(float3(.64,.78,.976),float3(1.,.999,.99),saturate(.46+hard+edge*.52)):cloud+.09;
        c=lerp(c,paint,.84*lobes);
    }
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
    if(mode.z==12){
        // Sunbeams converge on the overhead surface, with no vertical seam.
        float3 top=mode.x==1?float3(.19,.962,.932):mode.x==2?float3(.94,.582,.88):float3(.236,.54,.987);
        float g=saturate(.44+.56*d.y),t=eye.w*.014;
        float3 c=lerp(float3(.018,.043,.185),float3(.012,.36,.571),g);
        float2 uv=d.xz/(1.34+d.y);
        c=lerp(c,top,g*g*g);
        float shaft=noise(float2(uv.x*.098+t*.02,uv.y*.013)+.002*sin(uv.yx*7.+t)).r;
        c+=top*(.24*pow(saturate(shaft),3.)+.46*pow(saturate(dot(d,normalize(float3(.3,.78,-.51)))),17.));
        c+=stars(d*47.+vp.w)*.28;
        return float4(outRGB(c),1.);
    }
    if(mode.z==11&&d.y<=0.){
        float2 q=d.xz*.02/max(.085,-d.y+.08)+vp.w;
        float height=cloudField(q+float2(eye.w*.00022,0));
        float3 clouds=lerp(haze()*.94,float3(.99,.979,1.),smoothstep(.367,.59,height));
        return float4(outRGB(lerp(haze(),clouds,smoothstep(0.,.35,-d.y))),1);
    }
    bool water=d.y<0&&mode.z!=6&&mode.z!=8;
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
    if(mode.z==11)c=lerp(haze(),c,smoothstep(0.,.067,d.y));
    if(h<.252&&mode.z!=6&&mode.z!=7&&mode.z!=11)c=skyline(c,d,h,spread);
    if(water){
        if(mode.z==3||mode.z==10){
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

)HLSL" R"HLSL(
struct Building {float3 p:POSITION;float3 n:NORMAL;float3 c:COLOR;float glow:TEXCOORD;};
float3 projectSun(float3 p){
    float3 sun=source(),axis=normalize(cross(sun,float3(0,1,0)));
    float3 v=p*shadow.x;
    return float3(dot(v,axis),dot(v,cross(axis,sun)),.5+.49*dot(v,sun));
}
float4 shadowVS(Building b):SV_POSITION{
    // Planets move independently; keep them out of the static sun cache.
    return b.glow<=-13.?float4(0,0,-1,1):float4(projectSun(b.p),1);
}
// The library's four planets follow the same elliptical tracks as the
// inlaid brass orbits, with periods increasing towards the outer ring.
void movePlanet(inout Building b){
    float id=-20.-b.glow;
    float angle=.541;
    float3 x=float3(cos(angle),0.,sin(angle)),z=float3(-x.z,0.,x.x);
    float3 axis=normalize(float3(0.,1.,0.)+.401*x+.091*z);
    float3 eq=normalize(cross(axis,z)),back=cross(eq,axis);
    float a=1.743*id+.38, r=.372+id*.12;
    float3 v=normalize(axis*sin(a)+back*cos(a)),l=normalize(eq+axis*(id*.22-.34));
    float theta=a+eye.w*.047*pow(.372/r,1.5);
    b.p+=r*(l*(sin(theta)-sin(a))+v*(cos(theta)-cos(a)));
    b.glow=id==2.?.39:-4.;
}
struct Surface {
    float4 pos:SV_POSITION;float4 rgb:COLOR;float3 world:TEXCOORD0;float3 normal:TEXCOORD1;
    float4 shade:TEXCOORD2;nointerpolation float material:TEXCOORD3;float waterline:SV_ClipDistance0;
};
Surface shade(Building b,bool reflected){
    Surface o;
    if(b.glow<=-20.)movePlanet(b);
    else if(mode.z==11&&b.glow==-13.){
        float a=eye.w*.19;
        float2x2 rot=float2x2(cos(a),-sin(a),sin(a),cos(a));
        float2 hub=float2(-4.8,4.70);
        b.p.xy=mul(rot,b.p.xy-hub)+hub;b.n.xy=mul(rot,b.n.xy);b.glow=-2.;
    }else if(mode.z==12&&b.glow<=-15.){
        bool big=b.glow==-19.;
        float t=eye.w,side=b.p.z<0?1.:-1.;
        float a=big?t*.036:t*(.114+.018*(-15.-b.glow));
        if(big){
            float tail=saturate((side*b.p.x+1.)*.118);
            b.p.y+=.32*sin(t*.31+b.p.z*.057)+.78*tail*tail*sin(t*1.13-.59*side*b.p.x);
        }else b.p.y+=.13*sin(t*1.73+b.p.x*.56+b.p.z*.26);
        float2x2 rot=float2x2(cos(a),-sin(a),sin(a),cos(a));
        b.p.xz=mul(rot,b.p.xz);b.n.xz=mul(rot,b.n.xz);
        b.glow=big?.47:.72;
    }
    float3 p=b.p,n=b.n;
    o.material=max(0.,-b.glow);
    b.glow=saturate(b.glow);
    bool road=mode.z==1||mode.z==2;
    float surface=road?-1.386:-1.65;
    bool seaClip=mode.z<=4||mode.z==10;
    o.waterline=reflected?p.y-surface-(road?.085:.003):(mode.x&&seaClip?p.y+1.65:1.);
    if(reflected)p.y=2.*surface-p.y;
    o.pos=project(camera(p));
    float light=saturate(dot(n,source()))*optics.x;
    float sky=.5+.5*n.y;
    float3 lit;
    if(mode.x==1)lit=b.c*(float3(.586,.661,.747)+sky*.13+light*float3(.44,.382,.313));
    else if(mode.x==2)lit=b.c*(float3(.386,.317,.459)+sky*.144+light*float3(.635,.323,.157));
    else lit=b.c*(float3(.13,.169,.253)+sky*.066+light*float3(.119,.151,.193));
    // Bounce from the plaster facades, forest canopy and brass dome.
    float indoors=mode.z==4?1.:0.;
    if(indoors)lit=lerp(lit,b.c*float3(.49,.37,.29),mode.x==1?.23:.45);
    if(road&&mode.x==3)lit+=b.c*float3(.053,.054,.078);
    if(mode.z==3&&mode.x==1)lit*=float3(1.,1.04,.99);
    float hazeAmount=film.w*(mode.y==1?.0105:mode.y==2?.0088:mode.x==3?.0032:.0041);
    if(mode.z==3)hazeAmount*=2.5;
    if(mode.z==6)hazeAmount*=.49;
    if(mode.z==12)hazeAmount=film.w*.036;
    if(mode.z==7)lit=lerp(lit,b.c*(.73+.29*sky)*float3(1.,.882,.83),.43);
    if(mode.z==5&&mode.x==1)lit*=float3(1.07,1.028,.989);
    if(mode.z==6||mode.z==8||mode.z==9){
        float interior=1.-smoothstep(5.,10.,length(b.p.xz));
        lit+=b.c*interior*float3(.297,.191,.124);
        if(mode.z==8)lit+=b.c*(1.-interior)*float3(.09,.23,.285);
    }
    if(mode.z>=9){
        // Three light bands, colored penumbrae and sky bounce for the
        // illustrated worlds. Emissive objects keep their original colours.
        float k=.51+.19*smoothstep(-.32,-.226,n.y)+.17*smoothstep(.08,.19,light)+.15*smoothstep(.63,.70,light);
        float3 skyTint=mode.x==1?float3(1.06,1.04,1.12):mode.x==2?float3(1.12,.84,.826):float3(.53,.55,.86);
        if(mode.z==12)skyTint=lerp(float3(.49,.778,1.08),float3(.976,1.13,1.21),saturate(n.y*.6+.46));
        lit=lerp(lit,b.c*skyTint*k,.82);
    }
    float3 color=lerp(lit,b.c*tint.w,b.glow);
    if(road)hazeAmount*=1.9;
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
// Deterministic metre-scale relief. Reduce high frequencies as a surface
// recedes to keep oblique floors and fine wood grain stable in stereo.
float3 materialDetail(Surface i,float3 c,bool mirrored){
    float3 p=i.world,n=i.normal;
    float3 side=abs(n);
    float2 uv=side.y>.68?p.xz:side.x>side.z?p.zy:p.xy;
    float3 V=normalize(eye.xyz-p);
    float radius=length(eye.xyz-p);
    float mat=i.material;
    float detail=saturate(1.-radius*.022);
    float2 xy=uv*.042;
    // Fade bands when the projected pixel footprint exceeds a grain.
    float2 footprint=fwidth(uv);
    float span=max(footprint.x,footprint.y);
    float4 coarse=lerp(noise(xy),.5,smoothstep(.065,.19,span));
    float4 fine=lerp(noise(xy*4.87),.5,smoothstep(.012,.037,span));
    float micro=(fine.x-.5)*detail;
    float ridged=(coarse.x-.5)*.44+(fine.z-.5)*detail*.52;
    float3 albedo=1;
    float3 spec=0;
    float nV=abs(dot(V,n));
    float edge=(1.-nV)*(1.-nV);
    if(mat==1.||mat==8.){
        float vein=smoothstep(.42,.47,coarse.g+.11*fine.b)-smoothstep(.47,.55,coarse.g+.11*fine.b);
        albedo=1.+ridged*.22+micro*.19-vein*.065*detail;
        if(mat==8.&&!mirrored&&mode.x>0&&side.y>.85){
            float wet=mode.y==1?.67:mode.y==2?.08:.31;
            float2 off=(coarse.xy-.5)*float2(.004,.011)+(fine.zw-.5)*float2(.003,.008);
            float2 pick=i.pos.xy*vp.xy+off;
            float4 m=mirror.SampleLevel(clampEdge,pick,0);
            float3 glaze=m.rgb+float3(.11,.19,.31)*(1.-m.a);
            float f=wet*(.18+.98*edge+.35*coarse.b)*optics.y;
            spec=glaze*saturate(f);
            albedo*=1.-.72*saturate(f);
        }
    }else if(mat==2.){
        float2 u=float2(uv.x,uv.y*.08);
        if(side.y>.66)u=uv*float2(.085,1.);
        float2 warp=noise(u*.078+coarse.x*.003).xy;
        float2 grainStep=footprint*(side.y>.66?float2(.085,1.):float2(1.,.08));
        float fibers=lerp(noise(u*.71+warp*.008).y,.5,smoothstep(.003,.010,max(grainStep.x,grainStep.y)));
        albedo=1.+(warp.y-.5)*.19+(fibers-.5)*.25*detail+micro*.08;
    }else if(mat==3.)albedo=1.+.08*ridged+.14*micro;
    else if(mat==4.||mat==9.){
        float3 R=reflect(-V,n);
        float stripe=smoothstep(-.16,.115,R.y)*(1.-smoothstep(.12,.84,R.y));
        float shiny=pow(saturate(dot(R,source())),41.);
        albedo=1.+.12*micro;
        spec=(float3(.11,.16,.24)*(stripe*.62+edge*.64)+shiny*float3(.54,.47,.33))*(mat==9.?1.15:.8);
    }else if(mat==5.||mat==10.){
        float k=coarse.g*.41+fine.y*.28+noise(uv*.008).b*.31;
        albedo=lerp(float3(.67,.78,.71),float3(1.24,1.24,1.03),k)+.14*micro;
        if(mat==5.&&mode.x!=3)
            spec=float3(.12,.135,.032)*pow(saturate(dot(-V,source())),4.)*(.36+.54*coarse.r);
    }else if(mat==6.)albedo=1.+.23*ridged+.09*micro;
    else if(mat==7.)albedo=1.+micro*.22;
    else if(mat==11.){
        float speck=smoothstep(.48,.89,fine.z+.21*coarse.x);
        albedo=float3(1.17,1.04,1.12)*(.86+.22*coarse.g+.28*speck);
        spec=float3(.93,.42,.56)*(.098+.23*speck+.16*micro)*detail;
    }else albedo=1.+micro*.055;
    if(mode.z>=9)albedo=lerp(1.,albedo,.32);
    if(mode.z==7&&mat==12.){
        if(mirrored)return 0;
        float t=eye.w*.52;
        float2 q=p.xz;
        float2 offset=(noise(q*.012+float2(.002*t,.004*t)).rg-.5)*.026;
        float4 m=mirror.SampleLevel(clampEdge,i.pos.xy*vp.xy+offset,0);
        float3 reflected=m.rgb+(1.-m.a)*float3(.738,.568,.794);
        float2 tile=abs(frac(q*1.84+offset*3.5)-.5);
        float wave=sin(3.45*q.x+sin(q.y*2.+t)+t)+sin(q.y*4.35+1.51*sin(1.37*q.x-t)-t);
        float caustic=.084*exp2(-9.*abs(wave))+.064*smoothstep(.42,.5,max(tile.x,tile.y));
        float3 pool=lerp(float3(.013,.365,.59),float3(.068,.91,.885),.26+.44*coarse.r+caustic);
        pool+=float3(.68,.95,.976)*caustic;
        return lerp(pool,reflected,saturate((.12+.684*edge)*optics.y))+.088*micro;
    }
    float3 light=0;
    if(mode.z==6||mode.z==8||mode.z==9){
        float3 a=mode.z==6?float3(abs(p.x)-5.,p.y-.12,p.z+4.8):mode.z==8?p-float3(-2.66,-.55,-3.04):float3(abs(p.x)-2.65,p.y,p.z+2.76);
        float3 b=mode.z==6?p-float3(0.,-.4,5.5):float3(abs(p.x)-3.48,p.y-.26,p.z-2.93);
        float strength=mode.z==8?1.28+.058*sin(eye.w*4.5)+.037*sin(eye.w*9.):.76;
        light=float3(1.,.525,.214)*(strength*exp2(-.302*dot(a,a))+.58*exp2(-.34*dot(b,b)));
        if(mode.z==6)light+=float3(.4,.285,.139)*exp2(-.119*dot(p-float3(0,2.31,-2),p-float3(0,2.31,-2)));
    }else if(mode.z==12){
        float2 q=(p.xz+p.y*.32);
        float caustic=sin(q.x*2.9+sin(q.y*2.48+eye.w*.53))+sin(q.y*3.53-sin(q.x*1.6+eye.w*.59));
        float energy=.145*exp2(-10.*abs(caustic))*(1.-smoothstep(.21,.97,abs(n.x)));
        light=float3(.05,.91,1.)*(energy+.097+.12*edge);
    }else if(mode.z==1||mode.z==2){
        float2 lampXZ=float2(abs(p.x)-4.22,abs(frac(p.z/6.4+.5)-.5)*6.4-1.10);
        float d2=dot(lampXZ,lampXZ)+(p.y-.81)*(p.y-.81);
        float bounce=exp2(-.40*d2)+.7*exp2(-.098*d2);
        light=float3(1.,.435,.165)*bounce*(mode.x==1?.11:.49);
        light+=float3(.25,.073,.021)*exp2(-.72*abs(p.y-.26)-.38*abs(abs(p.x)-5.15));
    }else if(mode.z==4){
        float3 a=float3(abs(p.x)-3.29,p.y+.09,abs(p.z)-1.9);
        float3 b=p-float3(2.53,.18,-4.21);
        float2 u=float2(length(p.xz)-5.6,p.y-2.15);
        float e=.73*exp2(-.6*dot(a,a))+.56*exp2(-.245*dot(u,u))+.16;
        light=float3(1,.595,.287)*e+float3(.13,.55,.78)*exp2(-.40*dot(b,b));
        if(p.y>2.)light+=float3(.033,.072,.14);
    }else if(mode.z==3){
        float3 a=p-float3(-2.65,-.28,-2.45),b=p-float3(2.3,-.38,1.2);
        float3 l=p-float3(-5.,.3,-9.85),r=p-float3(6.3,.3,-8.3);
        light=float3(1,.48,.21)*(mode.x==1?.11:.70)*exp2(-.65*min(min(dot(a,a),dot(b,b)),min(dot(l,l),dot(r,r))));
    }
    float3 bounceTint=sqrt(max(c,.001));
    c+=light*(.18+bounceTint*.89)*i.rgb.a*tint.w;
    return c*albedo+spec*i.rgb.a;
}
float3 projected(Surface i,bool mirrored){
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
    if(mode.z!=0)color=materialDetail(i,color,mirrored);
    return color;
}
float4 buildingPS(Surface i):SV_TARGET{return float4(outRGB(projected(i,false)),1);}
float4 reflectionPS(Surface i):SV_TARGET{return float4(projected(i,true),1);}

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
    if(mode.y==0){
        float t=eye.w,phase=r.z*38.;
        height=frac(r.y-t*(.028+r.w*.024))*5.65;
        p=float3((r.x-.5)*8.4+.52*sin(t*.54+phase)+.28*cos(t*1.18+phase),
                 height-1.37,(r.z-.5)*23.+.51*sin(t*.8+phase));
        v=camera(p);dist=length(v);
        float turn=phase+t*(.88+.65*r.w),sn=sin(turn),cs=cos(turn);
        float2 corners=uv*float2(.66,.8+.2*cos(turn*1.7));
        v.xy+=float2(corners.x*cs-corners.y*sn,corners.x*sn+corners.y*cs)*(.014+.011*r.w);
        Drop petal;petal.pos=project(v);petal.uv=uv;
        petal.fade=smoothstep(.0,.45,height)*(1.-smoothstep(4.75,5.6,height))*
                   smoothstep(1.3,2.4,dist)*(1.-smoothstep(7.,12.,dist))*(.31+.38*r.w);
        return petal;
    }else if(snow){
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
    if(mode.y==0){
        float2 p=i.uv;p.x*=1.-.25*p.y;
        float opacity=1.-smoothstep(.4,1.,dot(p,p));
        return float4(outRGB(lerp(float3(.97,.41,.55),float3(1.,.9,.78),saturate(.5+.5*p.y))),i.fade*opacity);
    }
    bool snow=mode.y==2;
    float v=dot(i.uv,i.uv);
    float alpha=snow?(.41*(1-smoothstep(.12,.97,v))+.59*(1-smoothstep(.02,.44,v))):
         .51*(1.-abs(i.uv.x))*(1.-i.uv.y*i.uv.y);
    return float4(outRGB(snow?float3(.952,.979,1.):float3(.758,.871,.981)),i.fade*alpha);
}
)HLSL" R"HLSL(
Texture2D<float4> ldr:register(t5);
Texture2D<float> zBuffer:register(t6);
Texture2D<float4> bright:register(t7);
float3 sceneColor(float2 q){return ldr.SampleLevel(clampEdge,q,0).rgb;}
float key(float3 c){return dot(c,float3(.30,.58,.12));}
float3 emit(float2 uv){
    float3 c=sceneColor(uv);
    float peak=max(max(c.r,c.g),c.b);
    return c*smoothstep(.64,.98,peak)*smoothstep(.2,.82,key(c));
}
float4 glarePS(Projection i):SV_TARGET{
    float2 uv=i.pos.xy*4.*vp.xy;
    float3 g=0;
    [unroll] for(int a=-2;a<=2;++a)
        [unroll] for(int b=-2;b<=2;++b){
            float2 o=float2(a,b);
            g+=emit(uv+vp.xy*o*2.)*exp2(-.50*dot(o,o));
        }
    return float4(g*.116,1);
}
float eyeDepth(int2 pixel){
    int2 dims=int2(round(1./vp.xy));
    float z=zBuffer.Load(int3(clamp(pixel,0,dims-1),0));
    return .035/(z+.035/260.);
}
// Opposed depth samples cancel the slope of planar walls. Limit the reach
// in view space so foreground objects cannot cast halos across a valley.
float cavity(float dz,float span){
    return dz*rsqrt(span*span+dz*dz)*saturate(1.-abs(dz)*1.35);
}
float contact(int2 xy){
    float z=eyeDepth(xy);
    if(z>48.)return 1.;
    float stepM=2.*vp.y*z/lens.y;
    float radius=clamp(.28/stepM,2.,46.);
    float occ=0;
    [unroll]for(int k=0;k<8;k++){
        float a=k*1.1999816;
        float r=1.+radius*(float(k)*k/55.+.04);
        int2 delta=int2(round(float2(cos(a),sin(a))*r));
        float span=max(.004,r*stepM);
        float da=z-eyeDepth(xy+delta),db=z-eyeDepth(xy-delta);
        float valley=cavity(da,span)+cavity(db,span);
        occ+=saturate(valley-.053);
    }
    return 1.-.093*occ;
}
float3 antialias(float2 uv){
    float2 d=vp.xy;
    float3 center=sceneColor(uv);
    float lt=key(sceneColor(uv-d)),rt=key(sceneColor(uv+float2(d.x,-d.y)));
    float lb=key(sceneColor(uv+float2(-d.x,d.y))),rb=key(sceneColor(uv+d));
    float high=max(max(lt,lb),max(rt,rb)),low=min(min(lt,lb),min(rt,rb));
    if(high-low<.058)return center;
    float2 edge=float2(-(lt+rt-lb-rb),lt+lb-rt-rb);
    float2 dir=clamp(edge/(min(abs(edge.x),abs(edge.y))+.096),-5.,5.)*d;
    float3 candidate=.5*(sceneColor(uv-dir/6.)+sceneColor(uv+dir/6.));
    float3 extended=candidate*.5+.25*(sceneColor(uv-dir*.5)+sceneColor(uv+dir*.5));
    float l=key(extended);
    return lerp(center,l>high||l<low?candidate:extended,.85);
}
float3 halo(float2 p){return bright.SampleLevel(clampEdge,p,0).rgb;}
float4 finishPS(Projection i):SV_TARGET{
    float2 uv=i.pos.xy*vp.xy;
    float3 c=antialias(uv);
    float3 g=halo(uv)*.20;
    [unroll]for(int j=0;j<12;j++){
        float a=j*2.39996;
        float2 step=vp.xy*(4.+.12*j*j)*float2(cos(a),sin(a));
        g+=halo(uv+step)*.06666667;
    }
    float shade=contact(int2(i.pos.xy));
    c*=lerp(shade,1.,smoothstep(.48,.93,key(c)));
    if(mode.z>=9){
        int2 pos=int2(i.pos.xy);
        float z=eyeDepth(pos);
        float nearEdge=min(min(eyeDepth(pos+int2(1,0)),eyeDepth(pos+int2(0,1))),
                           min(eyeDepth(pos-int2(1,0)),eyeDepth(pos-int2(0,1))));
        float ink=smoothstep(.044,.17,(z-nearEdge)/max(.1,z));
        c=lerp(c,float3(.071,.098,.194),ink*.465);
        c=lerp(key(c).xxx,c,1.09);
    }
    float amount=mode.z==3?.12:mode.x==1?.13:mode.z==4?.36:.42;
    c+=tint.w*g*amount*(1.-c*.51);
    c=saturate((c-.33)*1.075+.33);
    return float4(shadow.z>.5?max(c/12.92,c*(c*(c*.305306011+.682171111)+.012522878)):c,1.);
}
)HLSL";
}
