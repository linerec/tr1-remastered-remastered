// view_moves BANK OUT [fixture|takes] [clip]. Eight samples, same player
// and FK as the DLL. Like filmview, write PNG off screen. The inspection
// mannequin is built on the measured skeleton, without loading a game mesh.
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <objidl.h>
#include <algorithm>
using std::min;
using std::max;
#include <gdiplus.h>
#include <cmath>
#include <string>
#include "../test/lara_moves_rig.h"
#include "../src/joint_limits.h"
#pragma comment(lib,"gdiplus.lib")

using namespace trmod;
using namespace moves;
using namespace moves::detail;
namespace {
constexpr int W=232,H=326,N=8,top=56,bottom=34;
constexpr float scale=.292f;
using RGB8=unsigned;
constexpr RGB8 sky=0xc9d3d5, ink=0x192b34, brick=0x907066, teal=0x168585,
               skin=0xd49a75, shirt=0x3ba7a6, leather=0x654033, hair=0x462d29;
struct Pixel { RGB8 colour; float z; };

static RGB8 shade(RGB8 c,float t,float spec=0) {
    const auto channel=[&](int k) {
        return unsigned(min(255.f,max(0.f,float((c>>k)&255)*t+spec)))<<k;
    };
    return channel(0)|channel(8)|channel(16);
}

struct Painter {
    static constexpr int ss=2;
    std::vector<Pixel> px;
    float yaw=0;
    V centre{};
    Painter():px(W*H*ss*ss) {}
    V screen(V a) const {
        V p=a-centre;
        const float d=-std::sin(yaw)*p.x-std::cos(yaw)*p.z;
        return {(std::cos(yaw)*p.x-std::sin(yaw)*p.z)*scale+W*.5f,
                (p.y*.995f+d*.10f)*scale+H*.5f,(d*.995f-p.y*.10f)*scale};
    }
    void set(int x,int y,float z,RGB8 c) {
        Pixel& p=px[size_t(y*W*ss+x)];
        if (z>p.z) p={c,z};
    }
    void background(float wall,float lip) {
        for (int y=0;y<H*ss;++y) for (int x=0;x<W*ss;++x) {
            const float u=float(x)/ss,v=float(y)/ss;
            float z=-10000;
            RGB8 c=shade(sky,.87f+.18f*v/H);
            if (wall>0 && std::fabs(std::cos(yaw))<.001f) {
                const float edge=W*.5f+scale*(wall-centre.z);
                const float topY=H*.5f+scale*(lip-centre.y);
                if (u>=edge && v>topY) {
                    c=shade(brick,u<edge+3 || v<topY+3 ? 1.5f :
                            std::fmod(v-topY,36*scale)<1 ? 1.16f : .9f);
                    z=-500;
                }
            } else if (wall>0) {
                const float h=wall-centre.z;
                const float east=((u-W*.5f)/scale+std::sin(yaw)*h)/std::cos(yaw);
                const float d=-std::sin(yaw)*east-std::cos(yaw)*h;
                const float worldY=((v-H*.5f)/scale-d*.10f)/.995f+centre.y;
                if (std::fabs(east)<1400 && worldY>lip) {
                    z=(d-.10f*(v-H*.5f)/scale)*scale/.995f;
                    const int row=int(std::floor(worldY/36));
                    const float bx=(east+centre.x)/105+(row&1)*.5f;
                    const float by=worldY/36;
                    const int seed=(int(std::floor(bx))*71+row*191)&31;
                    const float light=1.1f-.22f*v/H;
                    c=shade(worldY-lip<18 ? 0xe2c9a3 : (bx-std::floor(bx)<.035f || by-std::floor(by)<.09f) ? 0xb29c8b : brick,
                            light+float(seed-15)*.004f);
                }
            }
            // Keep the facade as a section behind the figure, including a bad take.
            px[size_t(y*W*ss+x)]={c,min(z,-500.f)};
        }
    }
    // A tapered limb in camera space with per-pixel depth, warm key and cool rim.
    void bone(V from,V to,float ra,float rb,RGB8 colour) {
        const V a=screen(from), b=screen(to), d=b-a;
        const float r=max(ra,rb)*scale;
        const int l=max(0,int((min(a.x,b.x)-r)*ss)), h=min(W*ss,int((max(a.x,b.x)+r)*ss)+1);
        const int t=max(0,int((min(a.y,b.y)-r)*ss)), j=min(H*ss,int((max(a.y,b.y)+r)*ss)+1);
        for (int y=t;y<j;++y) for (int x=l;x<h;++x) {
            const float dx=(x+.5f)/ss-a.x, dy=(y+.5f)/ss-a.y;
            const float u=std::clamp((dx*d.x+dy*d.y)/max(.00001f,d.x*d.x+d.y*d.y),0.f,1.f);
            const float radius=(ra+(rb-ra)*u)*scale;
            const float nx=(dx-d.x*u)/radius,ny=(dy-d.y*u)/radius;
            const float zz=1-nx*nx-ny*ny;
            if (zz<=0) continue;
            const float nz=std::sqrt(zz);
            const float key=.52f+.65f*max(0.f,-.4f*nx-.62f*ny+.67f*nz);
            set(x,y,a.z+d.z*u+nz*radius,shade(colour,key,36*std::pow(1-nz,3.f)+12*max(0.f,nx)));
        }
    }
    void shadow(const Pose& p,float wall,float lip) {
        for (const Joint& j:p.j) {
            V v=j.p;
            const float gap=std::fabs(wall-v.z);
            v.z=wall;
            v.y+=gap*.19f;
            v.x-=gap*.13f;
            if (v.y<lip) continue;
            const V a=screen(v);
            const float size=(40+gap*.3f)*scale*ss;
            const int b=int(a.y*ss), l=int(a.x*ss);
            for (int y=max(0,b-int(size));y<min(ss*H,b+int(size));++y)
                for (int x=max(0,l-int(size));x<min(ss*W,l+int(size));++x) {
                    Pixel& pxl=px[size_t(y*W*ss+x)];
                    const float u=(x-l)/size, v0=(y-b)/size;
                    if (pxl.z>-1000) pxl.colour=shade(pxl.colour,1-.36f*max(0.f,1-u*u-v0*v0)/(1+gap*.013f));
                }
        }
    }
    void figure(const Pose& p) {
        const Joint* j=p.j;
        const auto at=[&](int k){return j[k].p;};
        const auto along=[&](int k,V v){return at(k)+j[k].r*v;};
        const V neck=at(14), head=neck+j[14].r*posture::kMiddle;
        const V shoulder=(at(8)+at(11))*.5f;
        bone(at(0),at(7),48,39,shirt);
        bone(at(7),shoulder,39,60,shirt);
        bone(at(8),at(11),23,23,shirt);
        bone(shoulder,neck,34,21,skin);
        bone(neck,head,33,47,skin);
        bone(head,head+j[14].r.z*46,11,7,skin);
        bone(head-j[14].r.z*14,head-j[14].r.y*23,46,34,hair);
        const V knot=head-j[14].r.z*55;
        for (int b=0;b<8;++b) {
            const V a=knot+V{float(3*(b%2)),float(12*b),-float(5*b)};
            bone(a,a+V{0,12,-5},float(15-b),float(14-b),b==6 ? 0x925731 : hair);
        }
        for (float side:{-1.f,1.f}) {
            const V brow=head+j[14].r*V{side*23,-3,39};
            bone(brow,brow+j[14].r.x*(6*side),4,4,hair);
        }
        const V pack=shoulder-j[7].r.z*56;
        bone(pack,at(7)-j[7].r.z*49,45,36,leather);
        const V flap=pack-j[7].r.z*38+j[7].r.y*18;
        bone(flap-j[7].r.x*25,flap+j[7].r.x*25,13,13,0x90593d);
        bone(flap,flap-j[7].r.z*14,8,7,0xbda888);
        bone(at(1),at(4),42,42,0x5a4c42);
        bone(along(0,{-44,-17,0}),along(0,{44,-17,0}),19,19,ink);
        for (int s=0;s<2;++s) {
            const int a=limb[s],k=limb[2+s];
            bone(at(a),at(a+1),25,18,skin);
            bone(at(a+1),at(a+2),19,13,skin);
            bone(at(a+2),contact(p,s),16,19,ink);
            bone(at(k),at(k+1),40,26,skin);
            bone(at(k),at(k)+(at(k+1)-at(k))*.35f,42,38,0x59473d);
            bone(at(k+1),at(k+2),28,16,skin);
            bone(at(k+2),at(k+2)+(at(k+1)-at(k+2))*.43f,21,28,leather);
            bone(at(k+2),contact(p,2+s)+j[k+2].r.z*21,24,19,leather);
            bone(along(k,{s ? 43.f : -43.f,18,0}),along(k,{s ? 48.f : -48.f,87,-6}),20,16,ink);
        }
    }
    void paste(Gdiplus::Bitmap& dest,int col) {
        std::vector<unsigned> pixels(W*H);
        for (int y=0;y<H;++y) for (int x=0;x<W;++x) {
            unsigned c=0;
            for (int i=0;i<ss;++i) for (int k=0;k<ss;++k)
                c+=(px[size_t((y*ss+i)*W*ss+x*ss+k)].colour&0xfcfcfc)>>2;
            pixels[size_t(y*W+x)]=0xff000000|c;
        }
        Gdiplus::Bitmap b(W,H,W*4,PixelFormat32bppRGB,reinterpret_cast<BYTE*>(pixels.data()));
        Gdiplus::Graphics g(&dest);
        g.DrawImage(&b,col*W+1,top,W-2,H);
    }
};
static Gdiplus::Color colour(unsigned rgb) { return Gdiplus::Color(0xff000000|rgb); }
static void label(Gdiplus::Bitmap& b,int x,int y,int size,unsigned c,const wchar_t* s) {
    using namespace Gdiplus;
    Graphics g(&b);
    g.SetTextRenderingHint(TextRenderingHintAntiAliasGridFit);
    FontFamily family(L"Segoe UI");
    Font f(&family,float(size),FontStyleBold,UnitPixel);
    SolidBrush brush(colour(c));
    g.DrawString(s,-1,&f,PointF(float(x),float(y)),&brush);
}
static V root(const Frame& f) { return {float(f.root[0]),float(f.root[1]),float(f.root[2])}; }
static void put(float* p,V v) { p[0]=v.x; p[1]=v.y; p[2]=v.z; }
static Pose raw(const Frame& f) {
    Pose p{};
    for (int k=0;k<15;++k) {
        const auto q=f.q[k];
        using namespace street::blend_detail;
        p.j[k].r=quatToMat(normQuat({float(q[0]),float(q[1]),float(q[2]),float(q[3])}));
        if (k) p.j[k].p=p.j[parent[k]].p+p.j[parent[k]].r*measured.bone[k];
    }
    return p;
}

// Run exactly the game's last pass on every row, including rows between
// the eight reviewed samples, then checksum the quantized result.
static bool pack(const wchar_t* path) {
    unsigned a=1,b=0;
    std::vector<unsigned char> payload;
    const auto append=[&](const void* data,size_t size) {
        const auto bytes=static_cast<const unsigned char*>(data);
        payload.insert(payload.end(),bytes,bytes+size);
        for (size_t k=0;k<size;++k) {
            a=(a+bytes[k])%65521;
            b=(b+a)%65521;
        }
    };
    for (const Clip& c:bank().clips) {
        append(&c.h,sizeof c.h);
        Frame* first=bank().frames.data()+c.first;
        for (int i=0;i<c.h.count;++i) {
            Frame& f=first[i];
            Pose p=raw(f);
            joint_limits::mend(p.j);
            for (int k=0;k<15;++k) {
                const Quat q=street::blend_detail::matToQuat(p.j[k].r);
                const float v[]={q.w,q.x,q.y,q.z};
                for (int d=0;d<4;++d) f.q[k][d]=int16_t(std::lround(v[d]*32767));
            }
            if (i==c.h.count-1 && (c.h.flags&1)) memcpy(f.q,first->q,sizeof f.q);
            append(&f,sizeof f);
        }
    }
    const uint32_t head[]={0x31564d4c,unsigned(bank().clips.size()),(b<<16)|a};
    FILE* f=nullptr;
    if (_wfopen_s(&f,path,L"wb") || !f) return false;
    const bool written=fwrite(head,sizeof head,1,f)==1 && fwrite(payload.data(),payload.size(),1,f)==1;
    return fclose(f)==0 && written;
}
static bool sheet(const Clip& c,const wchar_t* folder,bool fixture,bool rear) {
    using namespace Gdiplus;
    Bitmap picture(N*W,top+H+bottom,PixelFormat32bppRGB);
    { Graphics g(&picture); g.Clear(colour(ink)); }
    wchar_t text[256];
    swprintf_s(text,L"%02u   /   %hs",unsigned(c.h.move),c.h.name);
    label(picture,14,9,25,0xf6f0de,text);
    swprintf_s(text,L"%u FRAMES     /     30 HZ     /     %s",unsigned(c.h.count),(c.h.flags&1) ? L"LOOP" : L"ONCE");
    label(picture,345,17,15,0x93cabe,text);
    label(picture,980,16,16,0xeed49e,rear ? L"REAR" : L"PROFILE");
    label(picture,1350,16,16,0xf6f0de,fixture ? L"MEASURED RIG     /     SYNTHETIC REHEARSAL" : L"MEASURED RIG     /     SELECTED TAKE");
    const Frame* frames=bank().frames.data()+c.first;
    Painter draw;
    const bool rope=(c.h.flags&2)!=0;
    draw.yaw=rear ? 0.f : -street::pi*.5f;
    reset();
    const bool edge=c.h.move==LedgeIdle || c.h.move==LedgeMove || c.h.move==Mantle || c.h.move==OverEave || c.h.move==Catch;
    const Frame& rim=frames[c.h.move==Catch ? c.h.count-1 : 0];
    const float lip=edge ? root(rim).y+contact(raw(rim),0).y : -10000.f;
    const bool run=c.h.move==WallRunL || c.h.move==WallRunR;
    const bool reel=c.h.move==RopeClimb || c.h.move==RopeDown;
    const bool push=c.h.move==WallPush;
    const bool hook=run || reel || push || c.h.move==WallStand;
    const bool freeWall=c.h.move==WallIdle;
    const float depth=hook ? 110.f : float(c.h.wall);
    const float pendulum=norm(measured.bone[2])+norm(measured.bone[3])+norm(measured.bone[14]);
    const float length=pendulum*1.28f;
    const int release=c.h.count/3;
    float theta=c.h.move==RopeSwing ? -std::atan2(length,pendulum) : 0.f;
    float speed=c.h.move==RopeLeap ? std::sqrt(2*434*9.81f*(1-std::cos(std::atan2(length,pendulum)))/length)/30 : 0.f;
    V travel=posture::spin({1,0,0},theta).y*length, flying{};
    int col=0;
    for (int n=-8;n<c.h.count;++n) {
        const int frame=max(0,n);
        const Frame& f=frames[frame];
        // Integrate a free pendulum at 30 Hz. Release keeps the tangent
        // velocity. The study uses the same level units as the controller.
        const float gravity=434.f*9.81f/900.f;

        const bool leap=c.h.move==RopeLeap;
        const bool dynamic=hook || freeWall || leap || c.h.move==RopeHang || c.h.move==RopeSwing;
        const float phase=float(frame)/(c.h.count-1);
        if (n>0 && (c.h.move==RopeSwing || leap)) {
            if (leap && frame>release) {
                flying.y+=gravity;
                travel=travel+flying;
            } else {
                speed-=gravity/length*std::sin(theta);
                theta+=speed;
                const V next=posture::spin({1,0,0},theta).y*length;
                flying=next-travel;
                travel=next;
            }
        }
        V origin=dynamic ? travel : root(f);
        const float lateral=float(c.h.x)*pendulum;
        if (hook || freeWall) origin={phase*lateral,reel ? (c.h.move==RopeClimb ? -1.f : 1.f)*phase*pendulum : 0,
                                       push ? -phase*pendulum : 0};
        Pose p=raw(f);
        Want w;
        w.move=Move(c.h.move);
        if (leap && frame<=release) w.move=RopeSwing;
        w.phase=phase;
        w.dir[0]=float(c.h.x); w.dir[1]=float(c.h.y);
        put(w.body,origin);
        if (depth) w.normal[2]=-1;
        if (w.move==RopeSwing) w.pitch=theta;

        const Mat swing=posture::spin({1,0,0},w.pitch)*posture::spin({0,0,1},w.roll);
        if (hook || freeWall) {
            // hook.cpp uses two staggered ray hits and a pair of grips
            // along the pivot line. city_climb uses four facade marks.
            const V up=unit(V{run ? lateral*.5f-origin.x : 0.f,-length,depth-origin.z});
            for (int i=0;i<2;++i) {
                const float s=i ? 1.f : -1.f;
                put(w.hand[i],freeWall ? origin+V{s*86,-255-s*18,depth} :
                    origin-V{0,680-382.f,0}+up*(i ? 6.f : 68.f));
                put(w.foot[i],freeWall ? origin+V{s*64,270-s*22,depth} :
                    origin+V{s*78,382-(i ? 96.f : 166.f),depth});
            }
            w.held=push ? 3 : 15;
        } else if (dynamic && w.move!=RopeLeap) {
            const float span=norm(measured.bone[8]-measured.bone[11]);
            for (int i=0;i<2;++i) {
                const int k=limb[i];
                const float reach=norm(measured.bone[k+1])+norm(measured.bone[k+2]);
                const float h=norm(measured.bone[7]+measured.bone[k])+reach-span*(i ? .47f : .14f);
                put(w.hand[i],origin-swing.y*h+swing.z*(span*.54f));
            }
            w.held|=3;
        }
        // Demonstrate the caller's side of the interface: lock each slow
        // support span at a single mark in level space.
        for (int i=0;i<4;++i) if (!dynamic && (f.plant&(1<<i)) && (c.h.wall || rope)) {
            int start=frame;
            while (start && (frames[start-1].plant&(1<<i))) --start;
            V at=root(frames[start])+contact(raw(frames[start]),i);
            if (edge && i>=2) continue;
            if (rope && i<2) {
                if (w.move!=RopeClimb && w.move!=RopeDown)
                    at=origin+swing*(at-root(frames[start]));
                if (w.move!=SlideLine) at.x=origin.x;
            }
            else if (c.h.wall) {
                at.z=float(c.h.wall);
                if (edge && w.move!=Mantle && w.move!=OverEave) at.y=lip;
            }
            put(i<2 ? w.hand[i] : w.foot[i-2],at);
            w.held|=uint8_t(1<<i);
        }
        want(w);
        if (!tick(measured,p,origin,0)) return false;
        if (n!=int(std::lround(float(col)*(c.h.count-1)/(N-1)))) continue;
        for (Joint& j:p.j) j.p=j.p+origin;
        draw.centre=origin+V{0,0,hook || freeWall ? -depth*.5f : depth*.22f};
        draw.background(depth,lip);
        if (depth) draw.shadow(p,depth,lip);
        if (rope && w.move!=RopeLeap) {
            const V a=contact(p,0), b=contact(p,1);
            V grip=(a+b)*.5f;
            if (w.move==SlideLine) {
                draw.bone(a,b,7,7,ink);
                draw.bone(grip-V{0,280,820},grip+V{0,280,820},6,6,leather);
            } else {
                if ((w.held&3)==1) grip=a;
                if ((w.held&3)==2) grip=b;
                const V high=a.y<b.y ? a : b, low=a.y<b.y ? b : a;
                const V lineUp=hook ? unit(high-low,swing.y*(-1)) : swing.y*(-1);
                draw.bone((w.held&3)==3 ? high : grip,grip+lineUp*1000,7,7,leather);
                draw.bone((w.held&3)==3 ? low : grip,grip+swing.y*1200,6,6,leather);
                if ((w.held&3)==3) draw.bone(a,b,6,6,leather);
            }
        }
        if (w.move==AimHook || w.move==FireHook) {
            // Grip axis only. The actual prop belongs to hook_model.
            const V a=contact(p,0), b=contact(p,1);
            draw.bone(b,a+(a-b)*.6f,12,11,0xad8349);
        }
        draw.figure(p);
        draw.paste(picture,col);
        swprintf_s(text,L"%03d      %s  %s  %s  %s",n,(w.held&1)?L"LH":L"  ",(w.held&2)?L"RH":L"  ",
                   (w.held&4)?L"LF":L"  ",(w.held&8)?L"RF":L"  ");
        label(picture,col*W+15,top+H+6,14,0xacf0df,text);
        ++col;
    }
    const CLSID png={0x557cf406,0x1a04,0x11d3,{0x9a,0x73,0,0,0xf8,0x1e,0xf3,0x2e}};
    wchar_t path[1024];
    swprintf_s(path,L"%ls\\%02u_%hs_%ls.png",folder,unsigned(c.h.move),c.h.name,rear ? L"rear" : L"side");
    return col==8 && picture.Save(path,&png,nullptr)==Ok;
}
}
int wmain(int argc,wchar_t** argv) {
    if (argc<3) { puts("view_moves BANK OUT [fixture|takes] [clip]"); return 2; }
    FILE* f=nullptr;
    if (_wfopen_s(&f,argv[1],L"rb") || !f) return 2;
    const bool ok=bank().read(f);
    fclose(f);
    if (!ok) return 3;
    const bool baking=argc==6 && wcscmp(argv[4],L"--bake")==0;
    if (baking && !pack(argv[5])) return 6;
    ULONG_PTR token=0;
    Gdiplus::GdiplusStartupInput input;
    if (Gdiplus::GdiplusStartup(&token,&input,nullptr)!=Gdiplus::Ok) return 4;
    int count=0;
    for (const auto& c:bank().clips) {
        wchar_t name[32];
        swprintf_s(name,L"%hs",c.h.name);
        if (!baking && argc>4 && wcscmp(argv[4],name)) continue;
        const bool fixture=argc>3 && !wcscmp(argv[3],L"fixture");
        if (!sheet(c,argv[2],fixture,false) || !sheet(c,argv[2],fixture,true)) { count=0; break; }
        count+=2;
    }
    Gdiplus::GdiplusShutdown(token);
    std::printf("%d sheets\n",count);
    return count ? 0 : 5;
}
