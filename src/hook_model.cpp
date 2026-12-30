// A cutter's stock, a spring drum and a four-fluke folding iron.
#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include "hook_model.h"
#include "rescue.h" // JOY rescue
#include "machine_paint.h"
#include "hook_model_story.h"
#include <cmath>
#include <cstdio>
#include <cstring>

namespace trmod { namespace hook_model {
using namespace kit;
void fired(){if(atHome() && hook_kept::allowed(true))hook_kept::give(hook_kept::Fired);}
void bite(V3 p){caught(p);}
namespace {
constexpr Paint brass{0xe4ad54,.23f,.97f}, edge{0xffdf93,.14f,.98f}, bronze{0x865734,.41f,.87f},
    steel{0x697985,.31f,.8f}, black{0x25292c,.42f,.6f}, green{0x073d35,.12f,.08f}, red{0xa02e1e,.32f,.4f},
    leather{0x54281b,.68f}, flax{0xd2b685,.85f}, walnut{0xffffff,.36f,.05f,PRINT}, print{0xffffff,.74f,0,PRINT};
constexpr float pi=3.14159265f;
const Mat axial=rz(-pi*.5f), faceOn=rx(pi*.5f);
void label(Mesh& m,float x,float y,float z,float w,float h,float u,float v,float du,float dv){
    m.with(print).sheet(x-w*.5f,y-h*.5f,x+w*.5f,y+h*.5f,z,u/width,v/height,(u+du)/width,(v+dv)/height);
}
void ellipse(Mesh& m,V3 c,float a,float b,float r,int n,int sides=6){
    std::vector<V3> p;
    for(int i=0;i<=n;++i){
        float t=2*pi*i/n;
        p.push_back(c+V3{a*std::cos(t),b*std::sin(t),0});
    }
    m.tube(p,r,sides);
}
struct Cut {
    int lod;
    int n(int a,int b,int c)const{return !lod?a:lod==1?b:c;}
    void screw(Mesh& m,V3 centre,float r)const{
        const auto save=m.at;
        m.put(save*move(centre)*faceOn).with(edge).lathe({{r,0},{r,.4f},{r*.8f,.8f},{0,.8f}},n(10,6,4));
        if(!lod)m.put(save*move(centre)*rz(centre.x)).with(black).box({-r*.7f,-.22f,.8f},{r*.7f,.22f,.9f});
        m.put(save);
    }
    // Carved as a run of oval sections. The end grain turns over the heel.
    void wood(Mesh& m,std::initializer_list<std::array<float,4>> cuts)const{
        const int l=n(24,14,8);
        int k=0;
        m.with(walnut);
        for(auto a:cuts){
            for(int j=0;j<=l;++j){
                const float t=2*pi*j/l,y=std::sin(t),z=std::cos(t);
                auto b=m.vertex({a[0],a[1]+y*a[2],z*a[3]}, {0,y*a[3],z*a[2]},
                    (8+1000.f*k/(cuts.size()-1))/width,(4+374.f*j/l)/height);
                if(k && j)m.face(b-l-2,b-1,b,b-l-1);
            }
            ++k;
        }
    }
    void body(Mesh& m)const{
        wood(m,{{-150,-28,23,10},{-147,-28,25,12},{-138,-27,24,12},{-118,-21,19,12},
            {-96,-15,16,11},{-84,-15,15,10},{-69,-17,12,9},{-53,-13,12,10},{-31,-9,13,12}});
        wood(m,{{36,-14,1,1},{41,-16,12,11},{48,-17,14,14},{62,-18,14,14},{88,-17,12,13},{100,-14,9,12},{102,-12,1,1}});
        m.with(bronze).round({-154,-53,-12},{-147,-3,12},3,1);
        m.put(move({-51,-35,0})*rz(-.28f));
        wood(m,{{-11,0,23,2},{-9,0,29,8},{0,0,30,11},{8,2,29,9},{12,4,22,2}});
        m.with(brass).round({-11,-30,-10},{10,-25,10},2,1);
        m.put({}).with(green).plate(-43,-22,44,11,-15,15,8,2,n(5,3,1),true);
        m.with(brass).tube({{-43,-13,0},{-37,-42,0},{-33,-44,0},{-23,-44,0},{-20,-21,0}},2,n(10,6,4));
        m.with(steel).tube({{-34,-21,0},{-34,-29,0},{-31,-34,0},{-28,-35,0}},2,n(10,6,4));
        m.put(axial).with(brass).lathe({{0,-43},{12,-43},{15,-40},{15,43},{12,47},{11,108},
            {14,111},{15,122},{13,124},{9,124},{8,120},{8,102}},n(36,16,8));
        m.with(black).lathe({{0,102},{8,102}},n(18,10,6));
        for(float x:{-38.f,34.f,103.f,116.f}){
            float r=x<40?16.f:x<110?13.f:15.5f;
            m.with(x==103?red:bronze).lathe({{r-2,x-3},{r,x-2},{r,x+2},{r-2,x+3}},n(32,16,8));
            if(!lod)m.with(edge).lathe({{r,x-2},{r+.4f,x-1},{r,x-.5f}},32);
        }
        if(lod<2){
            for(float x:{50.f,92.f})m.put(move({x,-16,0})*axial).with(brass).lathe({{12,-2},{15,-1},{15,2},{12,3}},n(24,12,6));
            m.put({}).with(black).plate(-19,13,27,18,-4,4,2,1,2,true);
            m.with(edge).plate(92,10,99,18,-2,2,2,.5f,2,true);
            for(float sign:{1.f,-1.f}){
                m.put(ry(sign<0?pi:0)).with(brass).plate(-40,-20,40,7,13,16,5,1,3);
                m.with(green).plate(-38,-18,38,5,15,16.6f,4,.6f,3);
                label(m,0,-3.6f,16.8f,60,16,4,390,802,250);
                for(float x:{-34.f,34.f})screw(m,{x,-6,16.6f},1.8f);
                m.with(steel).tube({{-24,-17,14},{-20,-22,24},{-5,-39,25},{6,-40,25},{16,-39,25},{28,-23,24},{29,-17,14}},3,8);
            }
        }else for(float sign:{-1.f,1.f}){
            m.put(ry(sign<0?pi:0));
            label(m,0,-3.6f,15.2f,60,16,4,390,802,250);
            m.with(steel).tube({{-23,-17,14},{-18,-23,24},{6,-40,25},{27,-22,24},{29,-17,14}},3,4);
        }
        m.put({});
        // The sling, spliced after a cut. Brass keepers and two rows of sailmaker's stitches.
        const int steps=n(36,18,8);
        auto sling=[](float t){return V3{-132+225*t,-39+16*t-67*std::sin(pi*t),-10-9*std::sin(pi*t)};};
        for(int i=0;i<steps;++i){
            float t=float(i)/steps;
            V3 a=sling(t),b=sling(float(i+1)/steps),d=b-a;
            float h=length(d)*.52f;
            m.put(move((a+b)*.5f)*rz(std::atan2(d.y,d.x))).with(t>.16f && t<.32f?bronze:leather)
                .box({-h,-1.7f,-6},{h,1.7f,6});
            if(!lod && t>.14f && t<.34f)for(float z:{-4.f,4.f})
                m.with(flax).tube({{-h*.72f,-1.9f,z},{h*.72f,-1.9f,z}},.65f,5);
        }
        for(float t:{0.f,.16f,.32f,1.f}){
            V3 p=sling(t),d=sling(t+.01f)-p;
            m.put(move(p)*rz(std::atan2(d.y,d.x))).with(brass).box({-2,-3,-8},{2,3,8});
        }
        if(lod<2){
            for(float sign:{-1.f,1.f}){
                m.put(move({-124,-24,sign*11})*ry(sign<0?pi:0)*faceOn).with(brass)
                    .lathe({{0,-2},{10,-2},{10,1},{9,2},{0,2}},n(24,12,6));
                m.put(move({-124,-24,sign*11})*ry(sign<0?pi:0));
                label(m,0,0,2.1f,14,14,829,396,171,171);
            }
            // The fairlead comes off the back of the spool, below the guard.
            m.put({}).with(flax).tube({{6,-64,0},{23,-63,0},{35,-58,0},{41,-50,0},{43,-37,0},{43,-19,0}},1.6f,8);
            m.with(steel).tube({{37,-18,7},{41,-31,6},{44,-33,0},{41,-31,-6},{37,-18,-7}},2,8);
        }
        m.put({}).with(brass).tube({sling(0),{-132,-31,0}},3).tube({sling(1),{93,-17,0}},3);
        if(!lod){
            for(int i=0;i<9;++i){
                float x=57.f+i*3.5f;
                m.put(move({x,-17,0})*axial).with(leather).lathe({{13,-.6f},{14,0},{13,.6f}},18);
            }
            m.put({}).with(brass).tube({{-140,-12,8},{-115,-9,9},{-96,-7,10},{-85,-8,10}},.64f,6);
            // Hammer marks under the muzzle band.
            for(int i=0;i<6;++i){
                float x=53.f+7*i;
                m.put(move({x,0,0})*rx(.3f+.39f*std::sin(x))).with(bronze).plate(-2,-.58f,2,.58f,10,11.83f-.019f*(x-47),.45f,0,1);
            }
        }
    }
    void wheel(Mesh& m)const{
        const int rim=n(40,20,10);
        m.put(faceOn).with(flax).lathe({{0,-16},{24,-16},{24,16},{0,16}},rim);
        if(!lod){
            std::vector<V3> coil;
            for(int i=0;i<=300;++i){
                const float t=float(i)/300,a=20*pi*t;
                coil.push_back({24*std::sin(a),-15+30*t,24*std::cos(a)});
            }
            m.tube(coil,1.64f,5);
        }
        for(float side:{-1.f,1.f}){
            Mat base=ry(side<0?pi:0);
            m.put(base*faceOn).with(black).lathe({{0,15},{27,15},{27,17},{0,17}},rim);
            m.with(brass).lathe({{24,17},{27,16},{29,18},{29,20},{28,21},{24,21},{23,20},{23,17}},rim);
            m.with(edge).lathe({{25,21},{26,21.55f},{27,21}},rim);
            m.with(bronze).lathe({{0,17},{12,17},{11,21},{9,23},{0,23}},n(24,12,6));
            m.with(edge).lathe({{7,22},{8,23},{6,25},{0,25}},n(24,12,6));
            for(int j=0;j<6;++j){
                Mat arm=base*rz(j*pi/3);
                if(lod==2){m.put(arm).with(brass).box({7,-3,16},{25,3,20});continue;}
                m.put(arm).with(brass).plate(7,-3,25,3,16,20,2,.7f,n(2,1,1));
                if(!lod){
                    screw(m,{20,0,20},1.45f);
                    for(int k=0;k<5;++k)m.put(arm*rz(k*pi/15)).with(bronze).box({28,-1.45f,17},{30,1.45f,20});
                }
            }
        }
        m.put(faceOn).with(steel).lathe({{5,23},{5,33},{4,34},{0,34}},n(16,10,6));
        m.put(rz(.63f)).with(edge);
        for(float x:{-9.f,9.f})ellipse(m,{x,0,34},8,6,2,n(20,10,6),n(8,5,4));
        m.with(brass).box({-3,-3,32},{3,3,36});
    }
    void iron(Mesh& m,bool open)const{
        int l=n(20,12,6);
        m.put(axial).with(steel).lathe({{0,0},{6,0},{7,3},{4,8},{4,33},{9,35},{10,39},{8,44},{3,47},{0,47}},l);
        m.with(brass).lathe({{4,28},{7,29},{7,33},{5,34}},l);
        for(int i=0;i<4;++i){
            Mat base=rx(i*pi*.5f+pi*.25f)*move({38,7,0});
            m.put(base*faceOn).with(brass).lathe({{0,-4},{4,-4},{4,4},{0,4}},n(12,8,4));
            m.put(base*rz(open?-1.17f:0.f)).with(steel);
            const std::vector<V3> curve={{2,0,0},{-3,2,0},{-10,4,0},{-20,5,0},{-27,3,0},{-31,0,0}};
            m.tube(curve,3,n(10,6,4));
            m.with(black).tube({curve[3],curve[4],curve[5],{-32,-2,0}},3.2f,n(10,6,4));
            m.put(base*rz(open?-1.17f:0.f)*move({-32,-2,0})*rz(-.22f))
                .with(steel).lathe({{.35f,-4},{3.2f,0},{3.2f,1}},n(10,6,4));
            m.put(base*rz(open?-1.17f:0.f));
            m.with(edge).tube({{-16,5,0},{-19,5,0}},3.32f,n(10,6,4));
            if(!lod)screw(m,{0,0,4},2);
        }
    }
};
void cabinet(Mesh&,Part);
void pictures(trmod::paint::Canvas&,bool);
#include "rescue_plate.inl" // JOY rescue
}
Mesh make(Part part,int lod){
    Mesh m;
    Cut cut{lod};
    if(part==Body)cut.body(m);
    else if(part==Drum)cut.wheel(m);
    else if(part==Open || part==Folded)cut.iron(m,part==Open);
    else if(part==BellPull){
        m.with(brass);
        ellipse(m,{},65,75,13,28,8);
        m.with(flax).tube({{0,72,0},{0,98,0},{0,188,58},{0,240,277},{0,324,427}},12,10);
        m.with(steel).tube({{0,1349,153},{0,1486,287}},24,10);
        m.put(move({0,1349,153})*faceOn).with(bronze).lathe({{0,-62},{76,-62},{83,-52},{83,50},{76,60},{0,60}},18);
        m.put(move({0,1349,216})).with(brass);ellipse(m,{},47,47,9,24);
        m.put({}).with(red).lathe({{14,69},{17,79},{17,105},{14,118}},12);
    }else if(part==Beacon){
        m.with(bronze).lathe({{0,-14},{63,-14},{73,4},{71,19},{59,27}},20);
        m.with({0xffce64,.2f,0,LAMP}).lathe({{56,23},{57,108},{44,126}},20);
        for(int i=0;i<6;++i)m.put(ry(i*pi/3)).with(black).box({-4,20,55},{4,130,61});
        m.put({}).with(brass).lathe({{63,112},{74,124},{43,159},{30,169},{0,169}},20);
        ellipse(m,{0,195,0},24,31,6,16);
    }else if(part>=Station)stationPlate(m,part); // JOY rescue
    else cabinet(m,part);
    return m;
}
std::vector<uint32_t> paint(bool korean,const wchar_t* pack){
    using trmod::paint::Canvas;
    Canvas c(width,height,0xff6c361f);
    for(int i=0;i<310;++i){
        float y=i*1.6f-50;
        std::vector<float> grain;
        for(int j=0;j<=64;++j){
            float x=j*16.f,d=(x-300)*.009f;
            grain.push_back(x);
            grain.push_back(y+8*std::sin(.008f*x+y*.03f)+19*std::exp(-d*d)*std::sin(y*.024f)+3*std::sin(x*.02f+i*.04f));
        }
        c.lines(grain,i%7<2?0x4c281608:0x35c68a51,1.3f+.76f*std::sin(i*7.f));
    }
    c.box(822,390,184,184,0xffa93525);
    c.ring(914,481,77,0xffeab565,6);
    c.text(L"7",L"Georgia",116,0xffffecba,824,397,180,Canvas::CENTRE,true);
    c.box(0,385,812,260,0xff113d3b);
    c.frame(12,395,786,238,0xffffd78b,5,25);
    c.frame(22,404,766,220,0xffb28948,2,19);
    c.text(L"K I N G S M E R E",L"Georgia",66,0xffffda8f,0,423,810,Canvas::CENTRE,true);
    c.text(L"LIFEBOAT    No. 7     /     1911",L"Georgia",42,0xffedc784,0,518,810,Canvas::CENTRE,true);
    pictures(c,korean);
    stationPrint(c,korean); // JOY rescue
    c.speckle(1911,.18f);
    auto out=c.rgba();
    // Last independent print in street.tex, outside the BC7 arrays. Home
    // can open before the city renderer. Older packs leave the blank mount.
    FILE* f=nullptr;
    if(pack && !_wfopen_s(&f,(std::wstring(pack)+L"\\trr_city\\street.tex").c_str(),L"rb") && f){
        constexpr int w=1024,h=640,bytes=w*h*4;
        char name[16]={};
        if(!fseek(f,-bytes-16,SEEK_END) && fread(name,1,16,f)==16 && !memcmp(name,"hook_crew\0",10)){
            std::vector<uint32_t> pixels(w*h);
            if(fread(pixels.data(),1,bytes,f)==bytes)
                for(int y=0;y<615;++y)for(int x=0;x<984;++x)
                    out[(20+y)*width+1044+x]=pixels[((2*y+1)*h/1230)*w+(2*x+1)*w/1968];
        }
        fclose(f);
    }
    return out;
}
namespace {
#include "hook_model_case.inl"
}
} }
