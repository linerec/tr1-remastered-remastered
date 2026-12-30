// From a work folder: cl /std:c++17 /O2 /EHsc /I../tree/src
// ../tree/tools/swash_view.cpp ../tree/src/swash.cpp ../tree/src/city_beach.cpp
// swash_view CITY.TRC [storm 0..1] [start second] [centre v]
#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#undef near
#undef small
#include "swash_bed.inl"
#include <chrono>
using namespace trmod;
using namespace swash;
struct Colour {
    float r,g,b;
    Colour mix(Colour c,float f) const {
        f=std::clamp(f,0.f,1.f);
        return {r+(c.r-r)*f,g+(c.g-g)*f,b+(c.b-b)*f};
    }
};
struct Picture {
    int w,h;
    std::vector<uint32_t> data;
    Picture(int x,int y):w(x),h(y),data(x*y,0x19242e) {}
    void dot(int x,int y,Colour c) {
        if (x>=0 && y>=0 && x<w && y<h)
            data[y*w+x]=(int(c.r)<<16)|(int(c.g)<<8)|int(c.b);
    }
    bool save(const char* name) {
        FILE* f=nullptr;
        if (fopen_s(&f,name,"wb")) return false;
        DWORD size=DWORD(data.size()*4);
        BITMAPFILEHEADER a={0x4d42,54+size,0,0,54};
        BITMAPINFOHEADER b={40,w,-h,1,32,0,size};
        fwrite(&a,14,1,f); fwrite(&b,40,1,f); fwrite(data.data(),size,1,f);
        return !fclose(f);
    }
};
void draw(const Grid& g,int moment,int centre,Picture& sheet) {
    Picture plan(width,rows);
    auto paint=[&](int k) {
        float y=g.bed[k],h=g.a.h[k],f=g.a.foam[k];
        if (y>8) return Colour{54,47,41};
        Colour sand=Colour{148,110,76}.mix({247,222,165},.45f+y*.47f);
        sand=sand.mix({102,80,60},g.damp[k]*.7f).mix({137,161,164},g.film[k]*.76f);
        float gradient=(g.bed[k-1]-g.bed[k+1]+g.bed[k-g.stride]-g.bed[k+g.stride])*.25f;
        sand=sand.mix({255,246,206},gradient).mix({90,67,52},-gradient);
        if (h>.003f) {
            sand=sand.mix({63,175,176},.36f+h*8).mix({17,55,97},sqrtf(h)*.96f);
            if (g.a.u[k]>.08f) sand=sand.mix({23,103,138},g.a.u[k]*.6f);
        }
        float slope=(g.a.h[k-1]-g.a.h[k+1]+g.bed[k-1]-g.bed[k+1])/dx;
        if (h>.003f) sand=sand.mix({10,46,71},slope*.47f).mix({118,213,216},-slope*.52f);
        return sand.mix({252,254,246},f*1.55f);
    };
    for (int j=0;j<rows;j++) for (int i=0;i<g.end[j];i++)
        plan.dot(i,rows-1-j,paint(g.index(i,j)));
    char name[40];
    sprintf_s(name,"plan%d.bmp",moment);
    plan.save(name);
    // Land in foreground, with an oblique view immediately below it.
    int x0=(moment%4)*390+4,y0=(moment/4)*640+4;
    for (int j=-63;j<=63;j++) {
        int z=centre+j;
        int first=g.end[centre]-174,previous=0;
        for (int i=169;i>=0;i--) {
            int k=g.index(first+i,z);
            Colour c=paint(k);
            if (first+i>=g.end[z]) continue;
            int y=339-2*i;
            float high=g.bed[k]>8 ? 1.65f : g.bed[k]+g.a.h[k];
            int b=565-i-int(25*high)-j/4;
            int last=previous && previous<b ? previous : b;
            previous=b;
            for (int a=0;a<3;a++) {
                int x=x0+(j+63)*3+a;
                sheet.dot(x,y0+y,c); sheet.dot(x,y0+y-1,c);
                for (int d=last;d<=b;d++) sheet.dot(x,y0+d,c);
            }
        }
    }
    // Short streamlines on the returning sheet, each one second long.
    for (int seed=0;seed<900;seed++) {
        uint32_t a=uint32_t(seed)*2654435761u;
        int j=int((a>>13)%120)-60,i=5+int((a^(a>>9))%160);
        int start=g.end[centre]-174;
        float x=float(i),z=float(j);
        for (int step=0;step<24;step++) {
            if (std::abs(z)>62 || x>=169) break;
            int k=g.index(start+int(x+.5f),centre+int(std::round(z)));
            if (g.a.h[k]<.004f || g.a.h[k]>.25f || g.a.u[k]<.18f) break;
            Colour c=paint(k).mix({188,246,235},.60f-.024f*step);
            int px=x0+int((z+63)*3)+1;
            sheet.dot(px,y0+339-int(2*x),c);
            sheet.dot(px,y0+565-int(x+25*(g.bed[k]+g.a.h[k])+z/4),c);
            x+=g.a.u[k]/(24*dx); z+=g.a.v[k]/(24*dx);
        }
    }
}
int wmain(int argc,wchar_t** argv) {
    if (argc<2) return 1;
    city::File file;
    std::string why;
    Grid g;
    if (!file.load(argv[1],why) || !shore(g,file)) return 2;
    float weather=argc>2 ? float(_wtof(argv[2])) : .42f;
    int start=argc>3 ? std::max(1,_wtoi(argv[3])) : 24;
    int centre=argc>4 ? _wtoi(argv[4])*8 : 57*8;
    if (centre<64 || centre>=rows-64 || weather<0 || weather>1) return 3;
    Sea sea{.104f,weather,.54f};
    g.fill(sea.tide);
    Picture sheet(1560,1280);
    int n=0,islands=0;
    float closest=57,fastest=0;
    auto begin=std::chrono::steady_clock::now();
    for (int step=1;n<8;step++) {
        g.step(&sea);
        if (step%15==0) {
            float near=57;
            int foam=0,film=0;
            for (int z=40;z<760;z++) for (int i=0;i<g.end[z];i++) {
                int k=g.index(i,z);
                float h=g.a.h[k];
                if (!(h>=0 && h<8) || (h && g.bed[k]>8) || !std::isfinite(g.a.u[k])) {
                    printf("bad t %.3f x%d z%d h%.3f y%.2f u%.3f\n",g.seconds,i,z,h,g.bed[k],g.a.u[k]); return 4;
                }
                if (h>.005f) near=std::min(near,57-(g.end[z]-i-.5f)*dx);
                if (h<.003f && g.film[k]>.1f) film++;
                if (g.a.foam[k]>.15f) foam++;
                if (h>.01f && h<.2f) fastest=std::max(fastest,g.a.u[k]);
            }
            closest=std::min(closest,near);
            if (step==int(hz*(start+1.5f*n))) {
                printf("%.1fs closest %.2fm foam %d film %d\n",g.seconds,near,foam,film);
                draw(g,n++,centre,sheet);
            }
        }
        for (int j=0;j<rows;j++) for (int i=0;i<g.end[j]-1;i++) {
            int k=g.index(i,j);
            const auto& h=g.b.h;
            if (!std::isfinite(g.a.u[k]) || g.a.h[k]>8) {
                printf("failed step %d %.4f %d %d h%g\n",step,g.seconds,i,j,g.a.h[k]);
                for(int m:{k,k+1,k-1,k-g.stride,k+g.stride}) printf("bed %.2f was h%.4g u%.4g v%.4g\n",g.bed[m],h[m],g.b.u[m],g.b.v[m]);
                return 6;
            }
            if (g.a.h[k]>.005f && h[k]<=.005f && !h[k-1] && !h[k+1] && !h[k-g.stride] && !h[k+g.stride]) islands++;
        }
    }
    printf("closest %.2f m, fastest retreat %.2f m/s, islands %d. %.3f s/s including checks and pictures\n",
        closest,fastest,islands,std::chrono::duration<double>(std::chrono::steady_clock::now()-begin).count()/g.seconds);
    return sheet.save("sheet.bmp") && !islands ? 0 : 5;
}
