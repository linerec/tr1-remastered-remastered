// deep_folk_map OUT.png hour [clock [weekday]]   (decimal hours, play seconds)
// Standalone, links only city_deep_folk.cpp and the Windows PNG writer.
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <objidl.h>
#include <gdiplus.h>
#include "../src/city_deep_folk.h"
#include <cstdio>
#include <cstdlib>
#pragma comment(lib,"gdiplus.lib")
namespace trmod { namespace city {
unsigned people_look(const char*, uint32_t k) { return k%32767; }
uint16_t people_wears(unsigned, uint32_t k) { return uint16_t(k); }
float people_pace(unsigned look, Act act, Manner, uint8_t) {
    return act==ActWalk ? 1.22f+.011f*(look%29) : 0.f;
}
} }
using namespace trmod::city;
using namespace trmod::city::deep;

namespace {
using namespace Gdiplus;
constexpr unsigned ink=0x132733, ground=0x203c49, metal=0x49707a, cream=0xfff4d9,
    brass=0xf6c376, jade=0x72e4c6, red=0xff8469, sky=0x84bdfa, chalk=0xb2c9ce;
Color color(unsigned rgb) { return Color(0xff000000|rgb); }
struct Sheet {
    Graphics& g;
    float x,y,m;
    float X(float u) const { return x+u*m; }
    float Y(float z) const { return y+z*m; }
    void box(float a,float b,float c,float d,unsigned rgb) {
        SolidBrush brush(color(rgb)); g.FillRectangle(&brush,X(a),Y(b),(c-a)*m,(d-b)*m);
    }
    void line(float a,float b,float c,float d,unsigned rgb,float w=1) {
        Pen pen(color(rgb),w); g.DrawLine(&pen,X(a),Y(b),X(c),Y(d));
    }
    void dot(float a,float b,float r,unsigned rgb) {
        SolidBrush brush(color(rgb)); g.FillEllipse(&brush,X(a-r),Y(b-r),2*r*m,2*r*m);
    }
    void label(float a,float b,const wchar_t* label_,unsigned rgb=chalk,float size=16) {
        SolidBrush brush(color(rgb)); Font font(L"Segoe UI",size,FontStyleRegular,UnitPixel);
        g.DrawString(label_,-1,&font,PointF(X(a),Y(b)),&brush);
    }
    void hall() {
        dot(0,0,28.16f,metal); dot(0,0,28,ground);
        Pen pen(color(metal),1.5f);
        g.DrawEllipse(&pen,X(-22.5f),Y(-22.5f),45*m,45*m);
        for (int s : {-1,1}) {
            box(s*27.f-6,-2.5f,s*27.f+6,2.5f,ground);
            for (int j=0;j<32;++j) {
                float a=(40+j*2.19f)*.0174533f;
                if (j>=16) a+=.174533f;
                line(s*22.9f*sinf(a),22.9f*cosf(a),s*25.2f*sinf(a),25.2f*cosf(a),metal);
            }
        }
        box(-3,-32,3,-24,ground);
        for (int j=0;j<8;++j) dot(22.5f*sinf(j*.785398f),22.5f*cosf(j*.785398f),.56f,metal);
        box(-15,-7,15,7,ink);
        for (float z:kStairZ) box(-14.7f,z-.55f,14.7f,z+.55f,ground);
        for (int j=-2;j<=2;++j) line(19.5f,j*2.8f-.8f,19.5f,j*2.8f+.8f,brass,2);
        box(-14.5f,11.5f,-9.5f,14.5f,metal); box(9.5f,-15.5f,14.5f,-12.5f,metal);
        label(-4,-5.8f,L"MOVING STAIRS",metal,13);
        label(-33,3,L"DOCKS"); label(25,3,L"MAIN LINE"); label(-10,-31,L"MARKET");
        label(-4,28.4f,L"STREET LIFT");
    }
    void platform(const Visit& v) {
        const bool high=v.room==High;
        box(-32,high ? -15.f : -17.f,32,high ? 0.f : 17.f,ground);
        if (high) {
            box(-32,-4.6f,32,0,ink); box(-21,-5,-19,-.7f,ground); box(-16.5f,-5,-14.5f,-.7f,ground);
        } else {
            box(-15,-2.78f,15,2.78f,ink);
            box(21,-14.7f,23,14.7f,metal);
        }
        const GraphicsState state=g.Save();
        g.SetClip(RectF(X(-32),Y(-17),64*m,34*m));
        for(int i=high ? 2 : 0;i<(high ? 3 : 2);++i) {
            float z=high ? kHighTrack : i==0 ? kTrack : -kTrack;
            box(-32,z-1.7f,32,z+1.7f,ink);
            const Train t=train(i,v.clock,v.hour);
            for (int side : {-1,1}) line(-32,z+side*.77f,32,z+side*.77f,metal);
            if (t.there && !shut(v.hour)) for (int j=0;j<4;++j) {
                const float a=t.x+car(j);
                if (fabsf(a)>39) continue;
                box(a-7.65f,z-1.38f,a+7.65f,z+1.38f,0x623744);
                for(int side : {-1,1}) for(int e : {-1,1}) {
                    const float u=a+e*kDoor;
                    line(u-.75f,z+side*1.38f,u+.75f,z+side*1.38f,t.door>.5f ? jade : brass,2);
                }
            }
        }
        g.Restore(state);
    }
    void draw(const Folk& f,Room room) {
        for (size_t j=0;j<f.trace.size();++j) {
            const Trace& t=f.trace[j];
            if (t.room!=room && !(room==Hall && t.room==Deep && t.p.y>-16.90f && fabsf(t.p.z)<2.78f && fabsf(t.p.x)<15)) continue;
            if (fabsf(t.p.x)>32 || fabsf(t.p.z)>32) continue;
            const PersonState& a=f.people[j].now;
            const unsigned rgb=t.line>=0 ? cream : t.p.y>.4f ? sky : t.flow ? jade : t.story ? brass : red;
            const float u=t.p.x,z=t.p.z;
            const float r=t.flow ? .259f : .29f;
            dot(u,z,r+.08f,ink);
            if(t.flow) line(u,z,u+sinf(a.yaw)*.79f,z+cosf(a.yaw)*.79f,rgb,1.8f);
            dot(u,z,r,rgb);
        }
    }
};
}
int wmain(int argc,wchar_t** argv) {
    if(argc<3) return 1;
    Visit v;
    v.hour=float(_wtof(argv[2]));
    v.clock=argc>3 ? _wtof(argv[3]) : 24;
    if(argc>4) v.weekday=_wtoi(argv[4]);
    Gdiplus::GdiplusStartupInput input;
    ULONG_PTR token=0;
    if(Gdiplus::GdiplusStartup(&token,&input,nullptr)!=Gdiplus::Ok) return 2;
    int status=0;
    {
        Gdiplus::Bitmap pic(1760,1080);
        Gdiplus::Graphics g(&pic);
        g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
        g.SetTextRenderingHint(Gdiplus::TextRenderingHintAntiAliasGridFit);
        g.Clear(color(ink));
        Sheet page{g,0,0,1},hall{g,447,558,12.6f},deep{g,1320,414,12.6f},high{g,1320,960,12.6f};
        Folk f;
        f.step(v);
        hall.hall(); deep.platform(v); hall.draw(f,Hall); deep.draw(f,Deep);
        int a=0; for(const Trace& t:f.trace) a+=t.room==Hall;
        wchar_t title[144];
        const int time=int(v.hour*60+.5f);
        swprintf_s(title,L"KINGSMERE    /    %02d:%02d      %s",time/60,time%60,v.weekday ? L"WORKDAY" : L"SUNDAY");
        page.label(44,24,title,cream,32);
        swprintf_s(title,L"01    Station Square     /     hall and galleries     %d",a);
        page.label(44,106,title,brass,21);
        swprintf_s(title,L"02    Station Square     /     island and side platforms     %d",int(f.people.size())-a);
        page.label(922,106,title,brass,21);
        v.room=High; f.step(v); high.platform(v); high.draw(f,High);
        swprintf_s(title,L"03    High Street     /     platform     %d",int(f.people.size()));
        page.label(922,712,title,brass,21);
        unsigned colors[]={jade,sky,brass,red,cream};
        const wchar_t* labels[]={L"Walking",L"Gallery",L"Waiting",L"Other activity",L"Aboard"};
        for (int i=0;i<5;++i) {
            page.dot(925.f+i*156,49,5,colors[i]); page.label(938.f+i*156,37,labels[i]);
        }
        page.line(45,1001,1712,1001,metal);
        page.line(48,1039,174,1039,brass,2); page.label(188,1027,L"10 m");
        page.label(921,1027,L"Each point is one person.   A short line shows the direction of travel.");
        const CLSID png={0x557cf406,0x1a04,0x11d3,{0x9a,0x73,0,0,0xf8,0x1e,0xf3,0x2e}};
        if (pic.Save(argv[1],&png)!=Gdiplus::Ok) status=3;
    }
    Gdiplus::GdiplusShutdown(token);
    return status;
}
