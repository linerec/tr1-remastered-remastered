#include "tide_bay.h" // JOY tide
#include "boat_water.h"
#include "swash.h" // JOY swash
#include "boat_course.h"
#include "ocean_spec.h"
#include <atomic>
#include <algorithm>
#include <mutex>

namespace trmod::cityphys {
float boat_bed(float,float,bool&);
bool boat_push(float,float,float,float&,float&);
}
namespace trmod::boat {
namespace {
std::atomic<float> clockSea{0},weatherSea{0},hourSea{12};
std::vector<uint8_t> pixels;
int width=0,heightMap=0;
float zeroX=0,zeroZ=0;
std::mutex coast;
std::vector<uint32_t> bank;
float smooth(float a,float b,float v) { float f=clamp((v-a)/(b-a)); return f*f*(3-2*f); }
struct Wave { float x,z,w,a,b,c,d,weight; };
struct Spectrum {
    std::vector<Wave> waves;
    Spectrum() {
        using namespace ocean_spec;
        Setup st;
        const Sea calm={6,60000,6,.45f,10}, rough={10.5f,70000,4,.7f,11};
        float dw=2*kPi/st.period;
        for(int i=0;i<3;++i) {
            float lo,hi;
            band(st,i,lo,hi);
            float dk=2*kPi/st.size[i];
            for(int j=0;j<256;++j) for(int l=0;l<256;++l) {
                float x=wavenumber(j,256,st.size[i]),z=wavenumber(l,256,st.size[i]);
                float k=std::hypot(x,z);
                // Mean over the boat's footprint. Short ripples shade the
                // planks but don't pitch a seven metre boat.
                if(k<=lo || k>hi || k>3.4f) continue;
                float a,b;
                gauss(st,i,j,l,a,b);
                float c=std::sqrt(energy(x,z,calm,st))*dk;
                float d=std::sqrt(energy(x,z,rough,st))*dk;
                if(c+d<.000002f) continue;
                float f=st.size[i]/512;
                float phase=-(x+z)*f;
                waves.push_back({x,z,std::floor(std::sqrt(9.81f*k)/dw)*dw,
                    a*std::cos(phase)-b*std::sin(phase),b*std::cos(phase)+a*std::sin(phase),
                    c,d-c,i==0?1.f:i==1?.8f:.55f});
            }
        }
    }
};
void waves(Water& a,float x,float z,const Harbour& h) {
    static const Spectrum spec;
    float dist=32,depth=30,loose=0,bed=30,calm=1-smooth(350.5f,351.5f,x/block);
    {
        const std::lock_guard<std::mutex> hold(coast);
        if(!pixels.empty()) {
            float u=clamp(((x-ox)*unit-zeroX)/1024-.5f,0,float(width-1));
            float v=clamp(((z+oz)*unit-zeroZ)/1024-.5f,0,float(heightMap-1));
            int i=(std::min)(int(u),width-2),j=(std::min)(int(v),heightMap-2);
            float f=u-i,g=v-j;
            auto channel=[&](int k) {
                auto p=&pixels[4*(i+width*j)+k];
                return ((p[0]*(1-f)+p[4]*f)*(1-g)+(p[4*width]*(1-f)+p[4*width+4]*f)*g)/255;
            };
            bed=32*channel(1); calm=channel(2);
        }
        if(!bank.empty() && x>0 && z>0 && x<511*block && z<511*block) {
            float u=x*4/block-.5f,v=z*4/block-.5f;
            int i=int(u),j=int(v);
            auto sample=[&](int shift) {
                auto read=[&](int p,int q){return float((bank[2048*q+p]>>shift)&255)/255;};
                float f=clamp(u-i),g=clamp(v-j);
                return (read(i,j)*(1-f)+read(i+1,j)*f)*(1-g)+(read(i,j+1)*(1-f)+read(i+1,j+1)*f)*g;
            };
            dist=32*sample(0)-16; depth=8*sample(8)-2; loose=smooth(.04f,.7f,std::abs(sample(16)*2-1));
        }
    }
    float quiet=(std::max)(calm,(1-loose)*(1-smooth(1,15,std::abs(dist))));
    float scale=(1-.86f*quiet)*(1-.86f*loose*(1-smooth(.08f,1.25f,depth)));
    float shallow=.82f*(1-smooth(.4f,7,bed+((std::max)(.03f,depth)-bed)*loose));
    // Direct inverse transform at the boat, combining conjugate pairs.
    for(const Wave& p:spec.waves) {
        float phase=p.x*(x-ox)+p.z*(z+oz)+p.w*h.time;
        float c=std::cos(phase),s=std::sin(phase),amp=(p.c+h.storm*p.d)*scale*(1-shallow*p.weight);
        a.height+=amp*(p.a*c-p.b*s);
        float slope=-amp*(p.a*s+p.b*c);
        a.dx+=p.x*slope; a.dz+=p.z*slope;
    }
    if(loose>0) {
        float t=h.time;
        float set=.68f+.23f*sinf(.254f*t+.063f*z)+.09f*sinf(.423f*t-.112f*z);
        float d=dist+.37f*sinf(z*.72f+.24f*t)+.19f*sinf(x*1.63f+z*.93f-t*.38f);
        float p=d*(.74f-.14f*smooth(0,9,d))+t*1.16f+.45f*sinf(.137f*z+.39f*t);
        float c=cosf(p+.39f*sinf(p));
        a.height+=loose*(1-smooth(9,15,dist))*(
            set*(.15f*c*(.72f+.28f*c)+.125f*smooth(-.66f,.94f,cosf(p-.37f))));
    }
}
}
bool oceanBounds(float uv[4]) {
    std::lock_guard<std::mutex> hold(coast);
    if(pixels.empty()) return false;
    uv[0]=1/(width*block); uv[1]=1/(heightMap*block);
    uv[2]=-zeroX/(width*1024.f); uv[3]=-zeroZ/(heightMap*1024.f);
    return true;
}
void mask(const uint8_t* data,int w,int h,float x,float z) {
    std::lock_guard<std::mutex> hold(coast);
    width=w; heightMap=h; zeroX=x; zeroZ=z;
    pixels.assign(data,data+size_t(w)*h*4);
}
void weather(double seconds,float rough,float hour) {
    hourSea=hour;
    clockSea=float(std::fmod(seconds,600.)); weatherSea=rough;
}
void shore(const uint32_t* map) {
    const std::lock_guard<std::mutex> hold(coast);
    bank.assign(map,map+2048*2048);
}
void Harbour::update() {
    time=clockSea; storm=weatherSea; hour=hourSea;
    gates=lock::leaves(gate);
}
Water Harbour::at(float x,float z) {
    Water a;
    const float still=tide::water(x/block,z/block);
    a.height=(still+2560)/unit;
    a.depth=(still-cityphys::boat_bed(x*unit,z*unit,a.sand))/unit;
    a.bed=a.height-a.depth;
    float v[2];
    if(lock::current((x-ox)*unit,(z+oz)*unit,v)) {
        a.streamX=v[0]/(unit*dt); a.streamZ=v[1]/(unit*dt);
    }
    if(!flat) {
        auto w=swash::at(x*unit,z*unit); // JOY swash
        if (!w.valid) waves(a,x,z,*this);
        else {
            a.height=(w.surface-swash::low)/unit;
            a.streamX=w.vx; a.streamZ=w.vz;
            auto east=swash::at(x*unit+128,z*unit), north=swash::at(x*unit,z*unit+128);
            if (east.valid) a.dx=(east.surface-w.surface)/128;
            if (north.valid) a.dz=(north.surface-w.surface)/128;
        }
    }
    deck(x,z,&a);
    return a;
}
bool Harbour::wall(float x,float z,float r,float& dx,float& dz) {
    if(cityphys::boat_push(x*unit,z*unit,r*unit,dx,dz)) { dx/=unit; dz/=unit; return true; }
    bool hit=false;
    cans([&](float u,float v,int,int) {
        float a=x-u,b=z-v,m=r+.43f;
        if(hit || std::abs(a)>=m || std::abs(b)>=m) return;
        float d=std::hypot(a,b);
        if(d>=m) return;
        dx=d>.001f?a*(m/d-1):m;
        dz=d>.001f?b*(m/d-1):0; hit=true;
    });
    if(hit) return true;
    for(int i=0;i<gates;++i) {
        auto& q=gate[i];
        float a=(q.bx-q.ax)/unit,b=(q.bz-q.az)/unit;
        float u=x-ox-q.ax/unit,v=z+oz-q.az/unit;
        float t=clamp((u*a+v*b)/(a*a+b*b+.00001f));
        u-=t*a; v-=t*b;
        float d=std::hypot(u,v), margin=r+q.half/unit;
        if(d<margin) {
            dx=d>.001f?u*(margin/d-1):margin;
            dz=d>.001f?v*(margin/d-1):0;
            return true;
        }
    }
    return false;
}
}
