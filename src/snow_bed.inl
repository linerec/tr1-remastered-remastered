// The snow of the town, its parks and its hill as something with a thickness (snow_marks.h): the paint of the houses has made the ground white; here
// what has pressed into it is taken away, lit and shaded, and the snow that nobody has touched gets its soft forms and its glints. Two maps that
// travel with the lens and wrap round: 35 m of it at 1.2 cm, 150 m at 7 cm. The card prints the marks itself. Included by city_gl.cpp.
namespace snow_bed {
namespace {
constexpr int kTile = 64;
struct Size { int n; float cell; };
constexpr Size kMap[2] = {{3072, 5.f}, {2048, 32.f}};
const char* const pressVS = R"GLSL(#version 450 core
layout(location=0) uniform vec4 map;          // its side, a cell, the least half width it can show
layout(location=1) uniform vec4 mark[192];
layout(location=0) out vec2 at;
layout(location=1) flat out vec4 what;        // half length, half width, kind, press
layout(location=2) flat out vec4 more;        // floor, seed, grey
void main() {
    int i=(gl_InstanceID>>2)*3, k=gl_InstanceID&3;
    vec4 a=mark[i], b=mark[i+1], c=mark[i+2];
    float least=map.z, thin=min(1.,b.y/least);
    b.xy=max(b.xy,vec2(least)); b.w*=mix(1.,thin,.55);
    vec2 q=vec2((gl_VertexID&1)*2-1,(gl_VertexID>>1)*2-1);
    at=q*(b.xy+vec2(max(30.,2.*map.y)));
    vec2 side=map.x>0. ? vec2(map.x) : vec2(1.), t=fract(a.xy/side);
    vec2 over=mix(vec2(1.),vec2(-1.),step(.5,t))*vec2(k&1,k>>1);
    vec2 p=t+over+(a.zw*at.x+vec2(a.w,-a.z)*at.y)/side;
    what=b; more=c;
    gl_Position=vec4(p*2.-1.,0.,1.);
}
)GLSL";
const char* const pressFS = R"GLSL(#version 450 core
layout(location=0) uniform vec4 map;
layout(location=0) in vec2 at;
layout(location=1) flat in vec4 what;
layout(location=2) flat in vec4 more;
layout(location=0) out vec4 pressed;          // how deep, what is pushed up beside it, how dirty
layout(location=1) out float high;
float hash(vec2 p) { p=fract(p*vec2(.1031,.1030)); p+=dot(p,p.yx+33.33); return fract((p.x+p.y)*p.x); }
float lump(vec2 p) {
    vec2 i=floor(p), f=fract(p); f=f*f*(3.-2.*f);
    return mix(mix(hash(i),hash(i+vec2(1,0)),f.x),mix(hash(i+vec2(0,1)),hash(i+1.),f.x),f.y);
}
float oval(vec2 p, vec2 r) { float k=length(p/r); return (k-1.)*min(r.x,r.y); }
void main() {
    float u=at.x, v=at.y, L=what.x, W=what.y, deep=1.;
    int kind=int(what.z+.5);
    float ragged=(lump(at*.11+more.y)-.5)*5.+(lump(at*.31+more.y*1.7)-.5)*3., d;
    float slope=9.;
    if (kind==0 || kind==7) {                 // a sole: the ball, the waist, the heel
        float ball=oval(vec2(u-.30*L,v-.05*W),vec2(.70*L,W)), heel=oval(vec2(u+.66*L,v),vec2(.34*L,.80*W));
        float waist=max(abs(u+.28*L)-.34*L,abs(v)-.56*W);
        d=min(min(ball,heel),waist);
        if (kind==0) deep=.80+.20*smoothstep(-.35,.35,sin((u+abs(v)*.7)*.62));       // the tread of her boots
        else { d=min(ball,heel); deep=u<-.32*L ? 1. : .86; }                          // a heel, and a smooth sole before it
        ragged*=.55; slope=7.;
    } else if (kind==1) {                     // a pad and four toes
        d=oval(vec2(u+.35*L,v),vec2(.55*L,.72*W));
        for (int i=0;i<4;i++) { float s=float(i)-1.5; d=min(d,oval(vec2(u-(.62-.13*abs(s))*L,v-s*.50*W),vec2(.30*L,.21*W))); }
        ragged*=.2; slope=4.;
    } else if (kind==2) {                     // a tyre: ribs along it, blocks across
        d=abs(v)-W; if (abs(u)>L+3.) discard;
        deep=.84+.16*smoothstep(-.2,.5,sin(v*6.2831/max(W*.62,6.))+.5*sin(u*.36+sign(v)*1.3));
        ragged*=.7;
    } else if (kind==3) {
        d=length(at)-L; float r=clamp(length(at)/L,0.,1.); deep=sqrt(1.-r*r*.92); slope=12.;
    } else if (kind==4) {
        d=oval(at,vec2(L,W)); float r=clamp(1.+d/min(L,W),0.,1.); deep=1.-.55*r*r*r; ragged*=2.2; slope=16.;
    } else if (kind==6) { d=max(abs(v)-W,abs(u)-L-3.); if (abs(u)>L+3.) discard; }
    else { vec2 q=abs(at)-vec2(L,W)+8.; d=length(max(q,0.))+min(max(q.x,q.y),0.)-8.; }
    d+=ragged;
    slope=max(slope,map.y*1.2);
    float in_=1.-smoothstep(-slope*.55,slope*.45,d);
    float rim=exp(-pow((d-slope*1.35)/(slope*.95),2.))*(.55+.75*lump(at*.07+more.y*3.1));
    if ((kind==2 || kind==6) && abs(u)>L) rim=0.;
    float press=in_*deep*what.w;
    if (press<.012 && rim<.03) discard;
    pressed=vec4(press,rim*what.w,in_*more.z,1.);
    high=(more.x+8192.)/131072.;
}
)GLSL";
const char* const fillVS = R"GLSL(#version 450 core
void main() { gl_Position=vec4(gl_VertexID==1 ? 3. : -1.,gl_VertexID==2 ? 3. : -1.,0.,1.); }
)GLSL";
const char* const fillFS = R"GLSL(#version 450 core
layout(location=0) uniform vec4 less;
layout(location=0) out vec4 pressed;
void main() { pressed=less; }
)GLSL";
const char* const snowFS = R"GLSL(
layout(binding=69) uniform sampler2D roofs;
layout(binding=112) uniform sampler2D fine;
layout(binding=113) uniform sampler2D wide;
layout(binding=114) uniform sampler2D fineHigh;
layout(binding=115) uniform sampler2D wideHigh;
layout(location=0) uniform vec4 lens;          // the middle of the maps
layout(location=1) uniform vec4 bed;           // how deep the snow lies (units), falling, frost
layout(location=2) uniform vec4 sides;         // the two maps' sides and cells
layout(location=3) uniform vec4 screen;
layout(location=0) in vec3 ray;
float rnd_(uvec2 q) { uint n=q.x*374761393u+q.y*668265263u; n=(n^(n>>13))*1274126177u; return float((n^(n>>16))&0xFFFFFFu)/16777215.; }
float noise_(vec2 p) {
    vec2 i=floor(p),f=fract(p); f=f*f*(3.-2.*f); uvec2 q=uvec2(ivec2(i)+65536);
    return mix(mix(rnd_(q),rnd_(q+uvec2(1,0)),f.x),mix(rnd_(q+uvec2(0,1)),rnd_(q+1u),f.x),f.y);
}
float snow_lid(vec3 p) {
    vec2 uv=(p.xz-F.over.xy)*F.over.z+.5;
    if (F.over.w<.5 || any(greaterThan(abs(uv-.5),vec2(.49)))) return 0.;
    vec2 q=uv*vec2(textureSize(roofs,0))-.5,f=fract(q); ivec2 i=ivec2(floor(q));
    vec4 h=(.5-vec4(texelFetch(roofs,i,0).r,texelFetch(roofs,i+ivec2(1,0),0).r,texelFetch(roofs,i+ivec2(0,1),0).r,texelFetch(roofs,i+1,0).r))*80000.;
    vec4 k=step(vec4(p.y+70.),h);
    return smoothstep(.15,.85,mix(mix(k.x,k.y,f.x),mix(k.z,k.w,f.x),f.y));
}
float near_=0., floor_=0.;                     // how much of the fine map counts here; the height of what is seen
vec3 marks(vec2 q) {                           // pressed, pushed up, dirt
    vec3 a=vec3(0.),b=vec3(0.);
    if (near_>0.) { vec2 t=q/sides.x; a=textureLod(fine,t,0.).rgb*step(abs(textureLod(fineHigh,t,0.).r*131072.-8192.-floor_),105.); }
    if (near_<1.) { vec2 t=q/sides.z; b=textureLod(wide,t,0.).rgb*step(abs(textureLod(wideHigh,t,0.).r*131072.-8192.-floor_),130.); }
    return mix(b,a,near_);
}
float height(vec2 q) { vec3 m=marks(q); return (m.y*.42*(1.-m.x)-m.x)*bed.x; }
vec3 seen(ivec2 c) {
    float z=texelFetch(streetDepth,c,0).r*2.-1., ahead=F.proj[2][3]*F.proj[3][2]/(z*F.proj[2][3]-F.proj[2][2]);
    vec2 q=(vec2(c)+.5)*screen.zw*2.-1.; float w=1./F.proj[2][3]; vec2 ab=(q-F.proj[2].xy*w)/vec2(F.proj[0][0],F.proj[1][1]);
    return (F.row[0].xyz*ab.x+F.row[1].xyz*ab.y+F.row[2].xyz*w)*vec3(1,-1,1)*ahead;
}
void main() {
    ivec2 c=ivec2(gl_FragCoord.xy-screen.xy);
    float z=texelFetch(streetDepth,c,0).r;
    if (z>=.9999999) discard;
    vec3 rel=seen(c),p=F.cam.xyz+rel;
    float d=length(rel);
    if (d>30000. || rel.y>0.) discard;
    float white=clamp(F.wet.z*1.9-.75*noise_(p.xz*.0031)-.35*noise_(p.xz*.019),0.,1.);
    if (white<.04) discard;
    vec3 x1=seen(c+ivec2(1,0))-rel,x2=rel-seen(c-ivec2(1,0)),y1=seen(c+ivec2(0,1))-rel,y2=rel-seen(c-ivec2(0,1));
    vec3 g=cross(dot(x1,x1)<dot(x2,x2) ? x1 : x2,dot(y1,y1)<dot(y2,y2) ? y1 : y2);
    g*=inversesqrt(max(dot(g,g),1e-12))*(g.y<0. ? -1. : 1.);
    float level_=smoothstep(.70,.88,g.y);
    if (level_<=0. || snow_lid(p)>.5) discard;
    vec2 off=abs(p.xz-lens.xy);
    near_=1.-smoothstep(.40,.47,max(off.x,off.y)/sides.x);
    if (max(off.x,off.y)>.48*sides.z) near_=-1.;
    floor_=p.y;
    // Into the hole: along the look, down to what is pressed there.
    vec2 run=rel.xz/max(-rel.y,.34*length(rel.xz));
    vec2 q=p.xz; float t=0.,h=0.;
    if (near_>=0.) {
        h=height(q);
        if (h<0.) {
            float step_=bed.x/9.,was=0.;
            for (int i=0;i<9 && -h>t;i++) { was=t; t+=step_; q=p.xz+run*t; h=height(q); }
            for (int i=0;i<3;i++) { float m=(was+t)*.5; q=p.xz+run*m; h=height(q); if (-h>m) was=m; else t=m; }
            q=p.xz+run*t; h=height(q);
        }
    }
    vec3 m=near_>=0. ? marks(q) : vec3(0.);
    float e=mix(sides.w,sides.y,max(near_,0.));
    vec2 tilt=near_>=0. ? vec2(height(q+vec2(e,0))-height(q-vec2(e,0)),height(q+vec2(0,e))-height(q-vec2(0,e)))/(2.*e) : vec2(0.);
    // Soft forms of what lies untouched: the wind has laid it down.
    float calm=1.-smoothstep(6000.,22000.,d);
    vec2 w=q*.0085,w2=q*.031; float s0=noise_(w),s1=noise_(w2);
    vec2 soft=vec2(noise_(w+vec2(.35,0))-s0,noise_(w+vec2(0,.35))-s0)*.34+vec2(noise_(w2+vec2(.3,0))-s1,noise_(w2+vec2(0,.3))-s1)*.13;
    tilt+=soft*calm*(1.-m.x)*(.5+.5*white);
    vec3 n=normalize(g+vec3(-tilt.x,0.,-tilt.y)*g.y);
    vec3 sun=F.sun.xyz,sky=mix(vec3(.33,.41,.55),vec3(.022,.029,.05),F.hour.x);
    sky=mix(sky,mix(vec3(.33,.35,.39),vec3(.058,.047,.040),F.hour.x),grey());
    vec3 warm=mix(vec3(1.34,1.20,.98),vec3(1.5,.72,.32),F.hour.y*(1.-.8*grey()));
    warm=mix(warm,F.disc.rgb*1.32,F.disc.w);
    float beam=F.sun.w*(1.-.92*grey());
    if (beam>.004) beam*=sunAt(rel)*rk_cloud_shade((p+vec3(0,2560,0))/434.);
    float lid=1.;                              // the edge of the hole keeps the sun from its floor
    if (beam>.004 && m.x+m.y>.02 && near_>=0.) {
        vec2 way=sun.xz/max(sun.y,.12);
        for (int i=1;i<=5;i++) { float up=bed.x*float(i)*.24; lid=min(lid,1.-smoothstep(0.,bed.x*.16,height(q+way*up)-h-up)); }
    }
    float ao=1.-.55*m.x*smoothstep(0.,.5,-h/max(bed.x,1.))+.07*m.y;
    vec3 lamps=lampsAt(p,n),flat_=lampsAt(p,g);
    vec3 low_=vec3(normalize(sun.xz+1e-4)*.62,.78); vec3 look_=vec3(low_.x,low_.z,low_.y);        // even a grey sky is brighter on one side
    vec3 was=sky*(.52+.60*max(0.,dot(g,look_)))+flat_+warm*beam*max(0.,dot(g,sun))+1e-4;
    vec3 now=(sky*(.52+.60*max(0.,dot(n,look_)))+lamps)*ao+warm*beam*max(0.,dot(n,sun))*lid;
    vec3 k=now/was;
    k*=mix(vec3(1.),vec3(.90,.945,1.),m.x);                                      // packed: bluer
    float bare=m.x*(1.-smoothstep(.30,.95,white*clamp(bed.x/26.,0.,1.)));             // thin snow: what is under it comes through
    k*=mix(vec3(1.),vec3(.43,.42,.41),clamp(m.z*.95+bare*.62,0.,1.));
    // Single crystals that send the light to the lens
    if (d<5200. && m.x<.4) {
        vec2 cell_=q/3.1; ivec2 id=ivec2(floor(cell_)); float r=rnd_(uvec2(id+65536));
        float turn=fract(r*57.+dot(floor(rel/d*61.),vec3(.37,.71,.53)));
        k*=1.+9.*step(.9925,turn)*step(.55,fract(r*9.7))*(1.-smoothstep(1500.,5200.,d))*(beam*.9+.25*dot(flat_,vec3(.33)))*(1.-smoothstep(.2,.48,length(fract(cell_)-.5)));
    }
    float way=air_way(d,2.*F.cam.y+rel.y+5120.,F.thin),show=level_*smoothstep(.04,.30,white)*(1.-smoothstep(22000.,30000.,d))*air_left(way,F.thin);
    k=mix(vec3(1.),clamp(k,vec3(.12),vec3(2.)),show);
    result=vec4(k*.5,1.);
}
)GLSL";
struct Extra {
    void(__stdcall* ClearTexSubImage)(GLuint, GLint, GLint, GLint, GLint, GLsizei, GLsizei, GLsizei, GLenum, GLenum, const void*) = nullptr;
    void(__stdcall* BlendEquation)(GLenum) = nullptr;
    void(__stdcall* Enablei)(GLenum, GLuint) = nullptr;
    void(__stdcall* Disablei)(GLenum, GLuint) = nullptr;
    void(__stdcall* GetIntegeri_v)(GLenum, GLuint, GLint*) = nullptr;
} more;
struct Bed {
    GLuint press = 0, fill = 0, snow = 0, array = 0, map[2] = {}, high[2] = {}, fb[2] = {}, only[2] = {};
    int at[2][2] = {};
    bool fresh = true, made = false;
    double then = 0;
    float less = 0;
    struct Foot { float x = 1e9f, y = 0, z = 0; } last[15];
    std::vector<snowmarks::Mark> take;
    struct Rest { float x, y, z, a; };
    std::unordered_map<uint64_t, Rest> lay;     // where each thing the game moves was pressed last
} bed;
void maps_go() {
    auto& b = bed;
    if (!b.made) return;
    gl.DeleteFramebuffers(2, b.fb); gl.DeleteFramebuffers(2, b.only);
    gl.DeleteTextures(2, b.map); gl.DeleteTextures(2, b.high);
    b.made = false;
}
bool maps_come() {
    auto& b = bed;
    if (b.made) return true;
    gl.CreateTextures(TEX2D, 2, b.map); gl.CreateTextures(TEX2D, 2, b.high);
    gl.CreateFramebuffers(2, b.fb); gl.CreateFramebuffers(2, b.only);
    bool good = true;
    for (int i = 0; i < 2; ++i) {
        gl.TextureStorage2D(b.map[i], 1, 0x8058, kMap[i].n, kMap[i].n);
        gl.TextureStorage2D(b.high[i], 1, 0x822A, kMap[i].n, kMap[i].n);
        for (GLuint t : {b.map[i], b.high[i]}) {
            const GLint how = t == b.map[i] ? 0x2601 : 0x2600;
            gl.TextureParameteri(t, 0x2801, how); gl.TextureParameteri(t, 0x2800, how);
            for (GLenum e : {0x2802u, 0x2803u}) gl.TextureParameteri(t, e, 0x2901);
        }
        const GLenum to[2] = {0x8CE0, 0x8CE1};
        gl.NamedFramebufferTexture(b.fb[i], to[0], b.map[i], 0); gl.NamedFramebufferTexture(b.fb[i], to[1], b.high[i], 0);
        gl.NamedFramebufferDrawBuffers(b.fb[i], 2, to);
        gl.NamedFramebufferTexture(b.only[i], to[0], b.map[i], 0);
        good = good && gl.CheckNamedFramebufferStatus(b.fb[i], FBO) == 0x8CD5 && gl.CheckNamedFramebufferStatus(b.only[i], FBO) == 0x8CD5;
    }
    b.made = true; b.fresh = true;
    if (!good) { log("snow: no maps for its marks"); maps_go(); }
    return good;
}
void clear(int i, int x, int z, int w, int h) {
    static const float none[4] = {};
    more.ClearTexSubImage(bed.map[i], 0, x, z, 0, w, h, 1, 0x1908, 0x1406, none);
    more.ClearTexSubImage(bed.high[i], 0, x, z, 0, w, h, 1, 0x1903, 0x1406, none);
}
// The maps go with the lens; what comes in at one side lies where the other went out, and is empty.
void follow(const double* cam) {
    auto& b = bed;
    for (int i = 0; i < 2; ++i) {
        const int n = kMap[i].n / kTile;
        const float tile = kMap[i].cell * kTile;
        const int to[2] = {int(std::floor(cam[0] / tile)), int(std::floor(cam[2] / tile))};
        if (b.fresh || std::abs(to[0] - b.at[i][0]) >= n || std::abs(to[1] - b.at[i][1]) >= n) clear(i, 0, 0, kMap[i].n, kMap[i].n);
        else for (int a = 0; a < 2; ++a) {
            const int by = to[a] - b.at[i][a], first = by > 0 ? b.at[i][a] + n / 2 : to[a] - n / 2;
            for (int k = 0; k < std::abs(by); ++k) {
                const int t = (((first + k) % n) + n) % n * kTile;
                a ? clear(i, 0, t, kMap[i].n, kTile) : clear(i, t, 0, kTile, kMap[i].n);
            }
        }
        b.at[i][0] = to[0]; b.at[i][1] = to[1];
    }
    b.fresh = false;
}
// Her own body: whatever of it touches the ground, boots, knees, hands, a back in a roll.
void hers(const FrameBlock& f) {
    if (f.body_at[3] <= 0 || !snowmarks::floor_at) return;
    for (int i = 0; i < 15; ++i) {
        const float *a = f.body[i * 2], *c = f.body[i * 2 + 1];
        const float ax = a[0] + f.cam[0], ay = a[1] + f.cam[1], az = a[2] + f.cam[2], cx = c[0] + f.cam[0], cy = c[1] + f.cam[1], cz = c[2] + f.cam[2];
        const bool foot = i == 5 || i == 8;
        const float mx = (ax + cx) * .5f, mz = (az + cz) * .5f, low = (std::min)(ay - a[3], cy - c[3]);
        const float floor = snowmarks::floor_at(mx, low + 130, mz);
        auto& was = bed.last[i];
        const float gone = std::hypot(mx - was.x, mz - was.z);
        if (!(low < floor + (foot ? 5.f : 9.f) && low > floor - 90)) { was.x = 1e9f; continue; }   // (the toe of the shape goes 23 units into the ground)
        const float l = std::hypot(cx - ax, cz - az), yaw = l > 14 ? std::atan2(cx - ax, cz - az) : 0.f, r = (std::max)(a[3], c[3]);
        if (foot && gone < 7.f) snowmarks::add(snowmarks::Boot, mx, floor, mz, yaw, 63, 24, 1.f);
        else if (!foot && gone > 2.f) snowmarks::add(snowmarks::Body, mx, floor, mz, yaw, l * .5f + r * .75f, r * .8f, .9f);
        else if (foot && gone < 300.f && low < floor - 12)       // it slides
            snowmarks::add(snowmarks::Runner, mx - (mx - was.x) * .5f, floor, mz - (mz - was.z) * .5f, std::atan2(mx - was.x, mz - was.z), gone * .5f, 21, .72f);
        was.x = mx; was.y = low; was.z = mz;
    }
}
void press(const View& v, const FrameBlock& f) {
    auto& b = bed;
    b.take.clear();
    { auto& q = snowmarks::queue(); const std::lock_guard<std::mutex> hold(q.gate); b.take.swap(q.list); }
    const double dt = v.seconds - b.then;
    b.then = v.seconds;
    if (dt > 0 && dt < 2) b.less += float(dt) * weather::snow() * 255.f / 110.f;                      // full snowfall fills them in under two minutes
    const bool drop = b.less >= 1.f;
    if (b.take.empty() && !drop) return;
    gl.BindVertexArray(b.array);
    for (GLenum e : {CULL, DEPTH, OFFSET, SCISSOR, STENCIL}) gl.Disable(e);
    gl.ColorMask(1, 1, 1, 1);
    if (drop) {
        const float by[4] = {std::floor(b.less) / 255.f, std::floor(b.less) / 255.f, std::floor(b.less) / 255.f, 0};
        b.less -= std::floor(b.less);
        gl.UseProgram(b.fill); gl.ProgramUniform4fv(b.fill, 0, 1, by);
        gl.Enable(BLEND); gl.BlendFuncSeparate(1, 1, 1, 1); more.BlendEquation(0x800B);
        for (int i = 0; i < 2; ++i) { gl.BindFramebuffer(0x8CA9, b.only[i]); gl.Viewport(0, 0, kMap[i].n, kMap[i].n); gl.DrawArraysInstanced(TRIS, 0, 3, 1); }
    }
    if (!b.take.empty()) {
        gl.UseProgram(b.press);
        gl.Enable(BLEND); gl.BlendFuncSeparate(1, 1, 1, 1); more.BlendEquation(0x8008);
        for (int i = 0; i < 2; ++i) {
            const float side = kMap[i].n * kMap[i].cell, far_ = side * .5f, m[4] = {side, kMap[i].cell, kMap[i].cell * (i ? .75f : .5f), 0};
            static std::vector<snowmarks::Mark> here;
            here.clear();
            for (const auto& q : b.take) if (std::fabs(q.x - f.cam[0]) < far_ - 700 && std::fabs(q.z - f.cam[2]) < far_ - 700) here.push_back(q);
            if (here.empty()) continue;
            gl.BindFramebuffer(0x8CA9, b.fb[i]); gl.Viewport(0, 0, kMap[i].n, kMap[i].n);
            more.Enablei(BLEND, 0); more.Disablei(BLEND, 1);
            gl.ProgramUniform4fv(b.press, 0, 1, m);
            for (size_t k = 0; k < here.size(); k += 64) {
                const int n = int((std::min)(size_t(64), here.size() - k));
                gl.ProgramUniform4fv(b.press, 1, n * 3, &here[k].x);
                gl.DrawArraysInstanced(5, 0, 4, n * 4);
            }
        }
    }
    more.BlendEquation(0x8006);
    gl.Disable(BLEND);
}
struct Units {                                    // what lay on the units this uses
    static constexpr GLuint unit[] = {111, 112, 113, 114, 115, 116, 69, 51, 102, 103, 104, 110};
    GLint tex[12], samp[12], active = 0, block = 0, ubo = 0, lamp = 0, lit = 0, ssbo = 0;
    static GLenum ask(int i) { return i == 11 ? 0x806A : i == 7 ? 0x8C1D : i == 8 || i == 9 || i == 10 ? (unit[i] == 102 ? 0x8069 : 0x8069) : 0x8069; }
    Units() {
        gl.GetIntegerv(0x84E0, &active); gl.GetIntegerv(0x8A28, &ubo); gl.GetIntegerv(0x90D3, &ssbo);
        more.GetIntegeri_v(0x8A28, 8, &block); more.GetIntegeri_v(0x90D3, 18, &lamp); more.GetIntegeri_v(0x90D3, 19, &lit);
        for (int i = 0; i < 12; ++i) { more.GetIntegeri_v(ask(i), unit[i], &tex[i]); more.GetIntegeri_v(0x8919, unit[i], &samp[i]); }
    }
    ~Units() {
        for (int i = 0; i < 12; ++i) { if (tex[i]) gl.BindTextureUnit(unit[i], GLuint(tex[i])); gl.BindSampler(unit[i], GLuint(samp[i])); }
        gl.BindBufferBase(UBO, 8, GLuint(block)); gl.BindBuffer(UBO, GLuint(ubo));
        gl.BindBufferBase(SSBO, 18, GLuint(lamp)); gl.BindBufferBase(SSBO, 19, GLuint(lit)); gl.BindBuffer(SSBO, GLuint(ssbo));
    }
};
}
void start(Loader load) {
    auto& b = bed;
    if (b.snow) return;
#define SNOW_GL(N) more.N = reinterpret_cast<decltype(more.N)>(load("gl" #N))
    SNOW_GL(ClearTexSubImage); SNOW_GL(BlendEquation); SNOW_GL(Enablei); SNOW_GL(Disablei); SNOW_GL(GetIntegeri_v);
#undef SNOW_GL
    if (!more.ClearTexSubImage || !more.BlendEquation || !more.Enablei || !more.Disablei || !more.GetIntegeri_v) return;
    program(b.press, {shader(0x8B31, {pressVS}, "snow marks"), shader(0x8B30, {pressFS}, "snow marks")}, "snow marks");
    program(b.fill, {shader(0x8B31, {fillVS}, "snow filling in"), shader(0x8B30, {fillFS}, "snow filling in")}, "snow filling in");
    program(b.snow, {shader(0x8B31, {glsl::head, litter_gl::bedVS}, "lying snow"),
                     shader(0x8B30, {glsl::head, CLOUDS_READ, "layout(binding=116) uniform sampler2D streetDepth;\n", litter_gl::lightBase, snowFS}, "lying snow")}, "lying snow");
    if (!made.settle({&b.press, &b.fill, &b.snow})) { log("snow: its marks do not compile"); b.snow = 0; return; }
    gl.CreateVertexArrays(1, &b.array);
    log("snow: marks ready");
}
void shut() {
    maps_go();
    if (bed.array) gl.DeleteVertexArrays(1, &bed.array);
    bed.array = 0; bed.snow = 0; bed.lay.clear(); bed.fresh = true;
    snowmarks::queue().on = false;
}
// Things the game moves: whatever has come to rest on the snow or rolls over it leaves its own outline.
void things(const Moving* list, unsigned n) {
    if (!snowmarks::on() || !snowmarks::floor_at || of_whom != two) return;
    auto& b = bed;
    if (b.lay.size() > 6000) b.lay.clear();
    for (unsigned i = 0; i < n; ++i) {
        const Moving& m = list[i];
        if (m.mesh >= st.outline.size() || (m.flags & 0x8000u)) continue;
        const auto& s = st.outline[m.mesh];
        const float ex = (s.high[0] - s.low[0]) * .5f * m.scale, ey = (s.high[1] - s.low[1]) * .5f * m.scale, ez = (s.high[2] - s.low[2]) * .5f * m.scale;
        if ((std::min)((std::min)(ex, ey), ez) < 1.2f) continue;                      // a sheet: the dark under a scooter, a poster; it has no weight
        if (ex <= 0 || (std::max)((std::max)(ex, ey), ez) > 420 || (std::max)((std::max)(ex, ey), ez) < 9) continue;
        if (std::fabs(m.p[0] - st.eye[0]) > 9000 || std::fabs(m.p[2] - st.eye[1]) > 9000) continue;
        const uint64_t key = uint64_t(m.mesh) << 40 ^ uint64_t(m.seed) << 8 ^ m.tint;
        const float x = m.q[0], y = m.q[1], z = m.q[2], w = m.q[3], tip = x + 2 * y + 3 * z;
        auto it = b.lay.find(key);
        if (it != b.lay.end() && std::fabs(it->second.x - m.p[0]) + std::fabs(it->second.z - m.p[2]) + std::fabs(it->second.y - m.p[1]) < 2.5f && std::fabs(it->second.a - tip) < .02f) continue;
        float came[2] = {it == b.lay.end() ? 0.f : m.p[0] - it->second.x, it == b.lay.end() ? 0.f : m.p[2] - it->second.z};
        b.lay[key] = {m.p[0], m.p[1], m.p[2], tip};
        const float axis[3][3] = {{1 - 2 * (y * y + z * z), 2 * (x * y + w * z), 2 * (x * z - w * y)}, {2 * (x * y - w * z), 1 - 2 * (x * x + z * z), 2 * (y * z + w * x)},
                                  {2 * (x * z + w * y), 2 * (y * z - w * x), 1 - 2 * (x * x + y * y)}};
        float half[3] = {ex, ey, ez};
        float mid[3] = {m.p[0], m.p[1], m.p[2]};
        for (int a = 0; a < 3; ++a) for (int k = 0; k < 3; ++k) mid[k] += axis[a][k] * (s.high[a] + s.low[a]) * .5f * m.scale;
        const float down = std::fabs(axis[0][1]) * ex + std::fabs(axis[1][1]) * ey + std::fabs(axis[2][1]) * ez, low = mid[1] - down;
        const float floor = snowmarks::floor_at(mid[0], low + 90, mid[2]);
        if (low - floor > 9 || low - floor < -24) continue;                             // (the footboard of a scooter hangs over the snow)
        float gone = std::hypot(came[0], came[1]);
        if (gone > 240) gone = came[0] = came[1] = 0;                                   // another one of its kind, or carried here
        const bool stands = axis[1][1] > .93f && s.foot[2] >= s.foot[0];
        if (stands && (!s.flat || (s.foot[2] - s.foot[0]) * m.scale < 32 || (s.foot[3] - s.foot[1]) * m.scale < 32)) {      // on wheels or legs: only these press, each its own line
            const float fx = (s.foot[2] - s.foot[0]) * .5f * m.scale, fz = (s.foot[3] - s.foot[1]) * .5f * m.scale;
            const float cx = (s.foot[2] + s.foot[0]) * .5f * m.scale, cz = (s.foot[3] + s.foot[1]) * .5f * m.scale;
            for (int c = 0; c < 4; ++c) {
                const float sx = c & 1 ? 1.f : -1.f, sz = c & 2 ? 1.f : -1.f;
                if ((fx < 16 && sx < 0) || (fz < 16 && sz < 0)) continue;
                const float dx = cx + (fx < 16 ? 0.f : sx * (fx - 7)), dz = cz + (fz < 16 ? 0.f : sz * (fz - 7));
                const float gx = m.p[0] + axis[0][0] * dx + axis[2][0] * dz - came[0] * .5f, gz = m.p[2] + axis[0][2] * dx + axis[2][2] * dz - came[1] * .5f;
                snowmarks::add(gone > 6 ? snowmarks::Tyre : snowmarks::Box, gx, floor, gz, gone > 2 ? std::atan2(came[0], came[1]) : std::atan2(axis[2][0], axis[2][2]), gone * .5f + 9, 8, .82f, .04f);
            }
            continue;
        }
        if (stands) {                                                                    // only as wide as what it stands on
            half[0] = (s.foot[2] - s.foot[0]) * .5f * m.scale; half[2] = (s.foot[3] - s.foot[1]) * .5f * m.scale;
            const float cx = (s.foot[2] + s.foot[0]) * .5f * m.scale, cz = (s.foot[3] + s.foot[1]) * .5f * m.scale;
            mid[0] = m.p[0] + axis[0][0] * cx + axis[2][0] * cz; mid[2] = m.p[2] + axis[0][2] * cx + axis[2][2] * cz;
        }
        int up = 0;
        for (int a = 1; a < 3; ++a) if (std::fabs(axis[a][1]) > std::fabs(axis[up][1])) up = a;
        const int p = up == 0 ? 1 : 0, q = up == 2 ? 1 : 2;                          // the two that lie along the ground
        const int l = half[p] > half[q] ? p : q, k = l == p ? q : p;
        const float most = (std::max)((std::max)(ex, ey), ez), least = (std::min)((std::min)(ex, ey), ez);
        const float yaw = std::atan2(axis[l][0], axis[l][2]);
        if (least > most * .82f && most < 120) snowmarks::add(snowmarks::Bowl, mid[0], floor, mid[2], yaw, most * .72f, most * .72f, .8f);
        else if (half[k] < half[l] * .3f && half[up] > half[l] * .6f) continue;         // a wheel on its edge: whoever drives it has told its way (wheels())
        else snowmarks::add(snowmarks::Box, mid[0], floor, mid[2], yaw, half[l], half[k], .74f, .03f);
    }
}
void lies(const View& v) {                        // before anything of this picture is told
    st.eye[0] = float(v.rows[3] - st.origin[0]); st.eye[1] = float(v.rows[11] - st.origin[2]);
    snowmarks::queue().on = bed.snow && !st.film && of_whom == two && !v.only && !v.under && v.snow > .03f;
    if (!snowmarks::on()) { maps_go(); bed.lay.clear(); }
}
void paint(const View& v, const FrameBlock& f, const double* cam, const Keep& outer) {
    auto& b = bed;
    if (!snowmarks::on() || !maps_come()) return;
    Keep keep; Units units;                       // (before the first change: whoever paints next needs the depth test)
    follow(cam);
    hers(f);
    press(v, f);
    gl.BindFramebuffer(FBO, GLuint(outer.fb));
    gl.Viewport(outer.view[0], outer.view[1], outer.view[2], outer.view[3]);
    keep_picture(GLuint(outer.fb), outer.view, f, cam, true);
    if (!st.was[1] || st.was_never) return;
    for (GLenum e : {CULL, DEPTH, OFFSET, SCISSOR, STENCIL}) gl.Disable(e);
    gl.DepthMask(0);
    gl.BindVertexArray(b.array);
    gl.BindBufferBase(UBO, 8, st.frame); gl.BindBufferBase(SSBO, 18, st.lamps); gl.BindBufferBase(SSBO, 19, st.lit);
    const GLuint hold[7] = {b.map[0], b.map[1], b.high[0], b.high[1], st.was[1], st.shadow, st.over}, on[7] = {112, 113, 114, 115, 116, 51, 69};
    for (int i = 0; i < 7; ++i) if (hold[i]) { gl.BindTextureUnit(on[i], hold[i]); gl.BindSampler(on[i], 0); }
    gl.UseProgram(b.snow);
    clouds::bind(b.snow);
    const float lens[4] = {float(cam[0]), float(cam[2]), 0, 0}, deep[4] = {(std::min)(40.f, 12.f + 44.f * v.snow), weather::snow(), 0, 0},
                sides[4] = {kMap[0].n * kMap[0].cell, kMap[0].cell, kMap[1].n * kMap[1].cell, kMap[1].cell},
                area[4] = {float(outer.view[0]), float(outer.view[1]), 1.f / float(outer.view[2]), 1.f / float(outer.view[3])};
    gl.ProgramUniform4fv(b.snow, 0, 1, lens); gl.ProgramUniform4fv(b.snow, 1, 1, deep); gl.ProgramUniform4fv(b.snow, 2, 1, sides); gl.ProgramUniform4fv(b.snow, 3, 1, area);
    gl.Enable(BLEND); gl.BlendFuncSeparate(0x0306, 0x0300, 0, 1);              // twice the product: darker and brighter
    gl.DrawArraysInstanced(TRIS, 0, 3, 1);
    gl.Disable(BLEND);
}
}
