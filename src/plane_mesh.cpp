// Formers, riveted skin and fittings. The open port side is a real cut in the skin.
#include "plane.h"
#include "strip_mesh.h"

namespace trmod { namespace strip {
using namespace kit;
using namespace plane;
namespace {
constexpr Paint ivory{0xe3ded0,.43f,.21f}, pine{0x134438,.32f,.42f}, grey{0x798787,.4f,.61f},
    rubber{0x1a1e20,.75f}, glass{0x243f49,.15f,.7f,GLASS}, brass{0xcc8f44,.31f,.65f},
    canvas{0x8a724d,.88f}, steel{0x454d4e,.37f,.8f}, white{0xfff6d7,.2f,0,LIT};
void skin(Mesh& q) {
    // z, half width, keel, crown
    const float station[][4]={{-9.2f,.09f,2.75f,3.07f},{-8.8f,.19f,2.58f,3.17f},{-6,.65f,1.67f,3.25f},
        {-4.5f,1,.86f,3.29f},{-3.32f,cabin,.72f,3.32f},{-1.58f,cabin,.72f,3.32f},
        {-.34f,cabin,.72f,3.32f},{.92f,cabin,.72f,3.32f},{2.16f,cabin,.72f,3.32f},
        {3.36f,1.05f,.74f,3.32f},{4.25f,1,.77f,3.24f},{5.06f,.85f,.88f,2.46f},
        {5.7f,.69f,1.02f,2.24f},{6.17f,.42f,1.24f,2.03f},{6.3f,.03f,1.48f,1.86f}};
    const float arc[][2]={{0,0},{.52f,.02f},{.89f,.075f},{1,.154f},{1,.33f},{1,.45f},{1,.53f},
        {1,.805f},{1,.87f},{.93f,.944f},{.69f,.989f},{0,1}};
    for(float side:{-1.f,1.f}) {
        auto at=[&](int i,int j) {
            const float* a=station[i];
            return V3{side*a[1]*arc[j][0],a[2]+arc[j][1]*(a[3]-a[2]),a[0]};
        };
        for(int i=0;i<14;++i) for(int j=0;j<11;++j) {
            if(i==4 && side<0 && j>=3 && j<8) continue;
            V3 a=at(i,j),b=at(i+1,j),c=at(i+1,j+1),d=at(i,j+1);
            bool screen=(i==9 && j>=6 && j<9) || (i==10 && j>=7);
            bool window=i>=4 && i<9 && j==6;
            q.with(screen || window?glass:j==4?pine:j==5 && i<10?Paint{0xd3b566}:ivory);
            if(window) {
                V3 pa=lerp(a,b,.16f),pb=lerp(a,b,.84f),pc=lerp(d,c,.84f),pd=lerp(d,c,.16f);
                q.quad(pa,pb,pc,pd);
                q.with(ivory).quad(a,pa,pd,d).quad(pb,b,c,pc);
                q.with(steel).tube({pa,pb,pc,pd,pa},.026f,6);
            } else q.quad(a,b,c,d);
            if(i>=3 && i<12 && j>1) q.with(screen?ivory:grey).tube({a,d},screen?.027f:.007f,5);
            if(i>=4 && i<=8 && (j==3 || j==8)) for(int k=0;k<11;++k) {
                V3 p=lerp(a,b,k/11.f),e{.011f,.009f,.009f};
                q.with(grey).box(p-e,p+e);
            }
        }
        q.with(ivory).tube({{0,3.24f,4.25f},{0,2.46f,5.06f}},.036f);
        // Painted moth with paired ochre eye spots.
        Mat mark=move({side*.804f,1.87f,5.32f})*ry(side*1.30f)*scale(.35f);
        for(float k:{-1.f,1.f}) {
            q.put(mark).with(pine).quad({0,-.18f,0},{k*.69f,-.48f,0},{k,.63f,0},{0,.16f,0});
            q.with(brass).quad({k*.45f,.18f,.012f},{k*.63f,.19f,.012f},{k*.65f,.36f,.012f},{k*.44f,.32f,.012f});
        }
        q.with(pine).tube({{0,-.48f,0},{0,.52f,0}},.068f);
        q.put({});
    }
    q.with(ivory).box({-.035f,1.48f,6.28f},{.035f,1.86f,6.31f});
}
void cabin_in(Mesh& q) {
    q.with(steel).box({-cabin,sill-.10f,-4.5f},{cabin,sill,4.5f});
    for(int i=-10;i<=10;++i) q.with(grey).box({i*.1f-.003f,sill,-4.3f},{i*.1f+.003f,sill+.009f,4.1f});
    for(float z:{-3.33f,-1.57f,-.34f,.92f,2.16f,3.36f}) {
        q.with(grey).tube({{-1.05f,sill,z},{-1.05f,2.96f,z},{-.74f,3.22f,z},{.74f,3.22f,z},{1.05f,2.96f,z},{1.05f,sill,z}},.046f);
    }
    for(float z:{-3.1f,-2.48f,-1.86f,-.9f,-.28f,.34f}) {
        q.with(canvas).round({.52f,1.49f,z-.28f},{1,1.59f,z+.28f},.045f);
        q.with(canvas).round({.91f,1.55f,z-.28f},{1.03f,2.11f,z+.28f},.06f);
        q.with(rubber).box({.89f,1.54f,z-.049f},{.91f,2.1f,z+.049f});
        q.with(grey).tube({{.56f,sill,z},{.56f,1.51f,z},{1,1.51f,z}},.024f);
    }
    for(int i=0;i<2;++i) {
        float x=i?.24f:-.23f;
        q.with({0x966c42}).box({x-.22f,sill,-4.18f},{x+.22f,1.88f+i*.18f,-3.44f});
        for(int j=0;j<3;++j) q.with(canvas).box({x-.221f,1.23f+j*.27f,-3.44f},{x+.221f,1.28f+j*.27f,-3.43f});
    }
    for(int i=-6;i<=6;++i) for(float side:{-1.f,1.f})
        q.with(rubber).tube({{i*.14f,1.13f,-3.38f},{i*.14f+side*.41f,2.07f,-3.38f},{i*.14f+side*.46f,2.12f,-4.15f}},.012f,5);
    q.with(steel).round({-.9f,1.46f,4.12f},{.9f,2.17f,4.55f},.09f);
    for(float side:{-1.f,1.f}) {
        float x=side*.5f;
        q.with(pine).round({x-.29f,1.48f,2.94f},{x+.29f,1.65f,3.56f},.07f);
        q.round({x-.29f,1.62f,2.94f},{x+.29f,2.41f,3.1f},.08f);
        q.with(grey).tube({{x,sill,3.24f},{x,1.52f,3.24f}},.07f);
        q.with(rubber).tube({{x-.17f,1.99f,3.8f},{x-.14f,1.87f,3.8f},{x+.14f,1.87f,3.8f},{x+.17f,1.99f,3.8f}},.019f);
        q.tube({{x,1.87f,3.8f},{x,1.87f,4.21f}},.035f);
        for(int j=0;j<6;++j) {
            q.put(move({x+(j%3-1)*.195f,1.85f+.19f*(j/3),4.12f})*rx(-pi/2));
            q.with(grey).lathe({{.084f,0},{.084f,.022f},{.071f,.03f}},16);
            q.with(rubber).lathe({{.071f,.029f},{0,.029f}},16);
            q.with({0xa2f7ab,.3f,0,LIT}).tube({{0,.032f,0},{.047f*cosf(j*2.f),.032f,.047f*sinf(j*2.f)}},.005f,4);
            q.put({});
        }
    }
    q.with({0xf63613,.2f,0,LIT}).round({-.085f,2.82f,3.82f},{.085f,2.89f,3.9f},.028f);
    q.with({0x6cff98,.3f,0,GRILLE}).round({-.23f,3.12f,-2.56f},{.23f,3.24f,-2.34f},.042f);
    for(float z:{-3.3f,-1.6f}) {
        q.with(steel).box({-1.14f,sill,z-.047f},{-.97f,3,z+.047f});
        for(int i=0;i<17;++i) {
            float y=1.19f+i*.106f;
            q.put(move({-.967f,y,z})*rz(-pi/2)).with(grey).lathe({{.017f,0},{.013f,.008f},{0,.011f}},10);
            q.put({}).with(grey).box({-1.06f,y,-.016f+z},{-1.02f,y+.011f,.016f+z});
        }
        q.with(grey).tube({{-.973f,1.12f,z-.042f},{-.973f,3,z-.042f}},.009f);
        q.with(brass).tube({{-1.14f,1.78f,z},{-1.21f,1.82f,z},{-1.21f,2.33f,z},{-1.14f,2.37f,z}},.021f);
    }
}
void sides(Mesh& q,float side) {
    if(side<0) {
        q.with(canvas).box({-.94f,1.25f,-1.544f},{-.914f,2.93f,-1.462f});
        for(int i=0;i<75;++i) {
            float y=1.25f+.022f*i;
            q.with({0x59492b}).box({-.914f,y,-1.543f},{-.91f,y+.006f,-1.463f});
        }
        q.with(grey).tube({{-.9f,1.67f,-1.56f},{-.9f,1.81f,-1.56f},{-.9f,1.81f,-1.445f},{-.9f,1.67f,-1.445f},{-.9f,1.67f,-1.56f}},.011f);
        for(int i=0;i<20;++i) {
            float z=-3.31f+i*.09f;
            q.put(move({-1.02f,sill,z})).with(grey).lathe({{.016f,0},{.013f,.012f},{0,.013f}},10);
        }
        q.put({});
    }
    Mat mirror=scale(side,1,1);
    q.put(mirror);
    // Taper and washout are built into the airfoil sections.
    auto point=[](float u,float a) {
        float chord=2.64f-.98f*u*u;
        return V3{u*10,3.48f+u*.16f+(.195f-.085f*u)*sinf(a),1.13f+chord*.5f*cosf(a)};
    };
    for(int j=0;j<12;++j) {
        float u=j/12.f,v=(j+1)/12.f;
        for(int k=0;k<20;++k) {
            float a=k*pi/10,b=(k+1)*pi/10;
            q.with(j==11?pine:ivory).quad(point(u,a),point(u,b),point(v,b),point(v,a));
            q.with(grey).tube({point(v,a),point(v,b)},.006f,4);
            if(j==11) q.with(pine).quad(point(v,a),point(v,b),point(v,-b),point(v,-a));
        }
    }
    q.with(grey).tube({{.85f,.99f,.53f},{5.6f,3.43f,1}},.075f);
    q.with(ivory).tube({{.86f,.99f,.61f},{5.6f,3.43f,1.07f}},.078f);
    q.with(steel).tube({{.72f,1.18f,0},{wheel,.415f,0}},.092f);
    q.with(grey).tube({{.67f,1.06f,-.85f},{wheel,.415f,0}},.046f);
    Mat motor=mirror*move({engine,2.83f,0})*rx(pi/2);
    q.put(motor).with(ivory).lathe({{0,-.85f},{.24f,-.61f},{.55f,.34f},{.69f,1.52f},{.65f,2.62f},{.42f,3.16f},{0,3.16f}},32);
    q.with(pine).lathe({{.656f,2.53f},{.652f,2.63f},{.474f,3.06f}},32);
    for(float z:{.81f,1.55f,2.38f}) q.with(steel).lathe({{.612f,z},{.694f,z},{.694f,z+.026f},{.61f,z+.026f}},28);
    q.with(steel).lathe({{.29f,3.13f},{.32f,3.37f},{.22f,3.63f},{.1f,3.78f},{0,3.8f}},24);
    q.put(mirror).with(rubber).round({engine-.29f,2.35f,2.8f},{engine+.29f,2.58f,3.14f},.103f);
    q.with(steel).tube({{engine+.5f,2.75f,1.45f},{engine+.83f,2.6f,1.26f},{engine+.88f,2.6f,.78f}},.127f);
    q.with(ivory).quad({0,3,-8.92f},{3.58f,3.12f,-9.12f},{3.58f,3.12f,-8.18f},{0,3,-6.88f});
    q.with(pine).tube({{0,3,-6.88f},{3.58f,3.12f,-8.18f}},.065f);
    q.with(ivory).quad({.1f,3,-9.13f},{.06f,5.9f,-9.18f},{.06f,5.9f,-8.1f},{.1f,3,-6.55f});
    q.with(pine).quad({.079f,5.04f,-9.18f},{.07f,5.62f,-9.18f},{.07f,5.62f,-7.94f},{.079f,5.04f,-7.62f});
    q.with(white).round({1.66f,3.37f,2.33f},{2.02f,3.59f,2.5f},.084f);
    q.put(mirror*move({10,3.64f,1.57f})*rz(-pi/2));
    q.with(steel).lathe({{.083f,-.016f},{.083f,.018f},{.064f,.023f}},20);
    q.with({side<0?0xbe2013u:0x21b066u,.2f,.7f,GLASS}).lathe({{.063f,.021f},{.06f,.044f},{.046f,.062f},{.025f,.074f},{0,.077f}},20);
    q.put({});
}
}
void aircraft(Mesh& q,Shape part) {
    if(part==Body) {
        skin(q); cabin_in(q);
        for(float side:{-1.f,1.f}) sides(q,side);
        q.with(grey).tube({{0,1.09f,4.54f},{0,.37f,4.54f}},.083f);
        for(auto a:gear) {
            float r=a.z>0?.345f:.416f;
            q.put(move(a+V3{0,r,0})*rz(pi/2)*scale(r));
            q.with(rubber).lathe({{.49f,-.34f},{.82f,-.34f},{1,-.18f},{1,.18f},{.82f,.34f},{.49f,.34f}},24);
            q.with(grey).lathe({{0,-.37f},{.46f,-.37f},{.58f,-.28f},{.58f,.28f},{.46f,.37f},{0,.37f}},16);
            for(float w:{-.125f,0.f,.125f}) q.with(steel).lathe({{1.002f,w},{1.002f,w+.025f}},24);
        }
        q.put({}).with({0xff321a,.23f,0,LIT}).round({-.095f,3.31f,-1.36f},{.095f,3.53f,-1.17f},.06f);
    }
    if(part==Door) {
        q.with(ivory).round({-1.19f,1.1f,-3.32f},{-1.13f,2.99f,-1.58f},.026f);
        q.with(pine).box({-1.206f,1.56f,-3.32f},{-1.18f,1.9f,-1.58f});
        q.with(glass).round({-1.212f,2.13f,-2.99f},{-1.19f,2.68f,-1.88f},.024f);
        q.with(steel).tube({{-1.19f,2,-1.81f},{-1.27f,2,-1.81f},{-1.27f,2,-2.12f}},.035f);
    }
    if(part==Ladder) {
        for(float a:{-.55f,.55f}) q.with(grey).tube({{-2.48f,0,hatch+a},{-1.08f,sill,hatch+a}},.044f);
        for(int i=1;i<=5;++i) {
            V3 p{-2.48f+i*.28f,sill*i/5,hatch};
            q.with(steel).box(p-V3{.14f,.044f,.54f},p+V3{.14f,0,.54f});
            q.with(brass).box(p-V3{.14f,.045f,.54f},p+V3{-.122f,.003f,.54f});
        }
    }
    if(part==Blades) for(int i=0;i<4;++i) {
        q.put(rz(pi*.5f*i)*ry(.29f)).with(rubber).quad({-.075f,.18f,0},{.08f,.18f,0},{.058f,prop,0},{-.125f,prop,0});
        q.with(brass).sheet(-.119f,prop-.078f,.058f,prop,.004f);
    }
    if(part==Disc) q.with({0x302e2e,.2f,0,SCREEN}).sheet(-prop,-prop,prop,prop,0);
    if(part==Track) q.with({0x211e16}).quad({-.125f,0,0},{-.125f,0,1},{.125f,0,1},{.125f,0,0});
    if(part==Wake) {
        q.with({0xfff6de,.4f,0,PAPER});
        for(int i=0;i<256;++i) q.sheet(0,-1,1,1,0,i/256.f,0,(i+1)/256.f,1);
    }
    if(part==Ticket) {
        constexpr Paint stock{0xffebc1,.9f,0,PRINT}, ink{0xa62a1b,.9f,0,PRINT};
        q.with(stock).sheet(-.031f,-.0155f,.027f,.0155f,0);
        unsigned seed=7;
        for(int i=0;i<31;++i) {
            seed=seed*1664525+1013904223;
            float y=-.0155f+.001f*i;
            q.sheet(.027f,y,.031f-.0036f*(seed>>24)/255.f,y+.001f,0);
        }
        for(float z:{-.0002f,.0002f}) {
            q.with(ink);
            for(float k:{-1.f,1.f}) {
                q.sheet(-.029f,k*.013f-.00045f,.027f,k*.013f+.00045f,z);
                q.sheet(k*.027f-.00045f,-.013f,k*.027f+.00045f,.013f,z);
            }
            for(int i=-4;i<=4;++i) q.sheet(.0032f*i,-.007f,.0032f*i+.0012f,.003f,z);
            q.quad({-.015f,.003f,z},{.015f,.003f,z},{0,.01f,z},{-.001f,.01f,z});
        }
    }
}
} }
