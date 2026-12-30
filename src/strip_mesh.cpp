#include "strip_mesh.h"

namespace trmod { namespace strip {
using namespace kit;
void make(Mesh& q,Shape part,const country::Field& f) {
    if(part>=Body) { aircraft(q,part); return; }
    constexpr Paint iron{0x44494a,.38f,.74f}, tin{0xa7a9a0,.31f,.83f}, black{0x231f19},
        green{0x465340,.38f,.34f}, oak{0x965f34,.78f}, brass{0xba8643,.3f,.7f};
    unsigned seed=7;
    auto rand01=[&] { seed=1664525*seed+1013904223; return float(seed>>8)/16777216; };
    auto up=[&](float x,float z) { return V3{x,ground(f,{x,0,z})+.023f,z}; };
    if(part==Turf) {
#ifdef STRIP_VIEW
        for(int z=-15;z<260;++z) for(int x=-55;x<55;++x) {
            auto a=up(float(x),float(z)); a.y-=.06f;
            q.with({0x494b35,.7f,0,CLOTH}).quad(a,up(a.x,a.z+1)-V3{0,.06f,0},up(a.x+1,a.z+1)-V3{0,.06f,0},up(a.x+1,a.z)-V3{0,.06f,0});
        }
#endif
        // Short grass and muddy hollows. The path still shows through the narrow cut.
        q.with({0x59613a,.65f,0,CLOTH});
        for(int z=-8;z<448;++z) for(int x=-23;x<23;++x) {
            auto a=up(x*.5f,z*.5f), b=up(x*.5f,z*.5f+.5f);
            q.quad(a,b,up(a.x+.5f,b.z),up(a.x+.5f,a.z));
        }
    } else if(part==SeaBed) {
        // Beyond the last terrain tile a sky pixel has no floor. Give the town's fog
        // the same finite endpoint across the join. Sit below the actual sea.
        constexpr float water=-2560.f/m-.18f;
        auto bed=[water](float x,float z) { return local({x,water,488*1024/m+z}); };
        q.with({0x344359,.62f,0,WALLS}).quad(bed(-3600,-3600),bed(-3600,3600),
                                              bed(3600,3600),bed(3600,-3600));
    } else if(part==BladesOfGrass) {
        for(int i=0;i<38000;++i) {
            const V3 p=up(rand01()*22.8f-11.4f,rand01()*228-5);
            float h=(.04f+rand01()*.11f)*(fabsf(p.x)>9?.97f:.54f);
            q.with({rand01()<.55f?0x81804aU:0x656433U,.56f,0,SKIN});
            for(int j=0;j<3;++j) {
                V3 t=p+V3{rand01()*.1f-.05f,h,rand01()*.1f-.05f};
                uint32_t k=q.vertex(p+V3{-.012f,0,0},{0,1,0});
                q.vertex(t,{0,1,0},.5f,1); q.vertex(p+V3{.012f,0,.01f},{0,1,0});
                q.tri(k,k+1,k+2);
            }
        }
    } else if(part==Lid) {
        q.with(iron).round({-.29f,-.03f,-.2f},{.29f,.046f,.2f},.014f);
        q.with({0x77766d,.2f,.8f,BRUSHED}).box({-.25f,.045f,-.175f},{.25f,.055f,.175f});
        for(int i=-5;i<=5;++i)
            q.with(tin).box({i*.038f-.006f,.055f,-.124f},{i*.038f+.006f,.062f,.124f});
        for(float x:{-.25f,.25f}) for(float z:{-.16f,.16f})
            q.put(move({x,0,z})).with(brass).lathe({{.015f,.045f},{.015f,.061f},{0,.061f}},6);
    } else if(part==Case) {
        q.with(iron).lathe({{.024f,-.02f},{.024f,.125f},{.079f,.13f}},8);
        q.with({0x996129,.4f,.48f}).round({-.125f,.12f,-.083f},{.125f,.285f,.083f},.018f);
        q.with(black).box({-.128f,.257f,-.087f},{.128f,.269f,.087f});
        q.with(tin).tube({{0,.235f,-.09f},{0,.425f,-.09f},{0,.447f,-.068f},{0,.447f,.068f},{0,.425f,.09f},{0,.235f,.09f}},.008f);
        q.with(iron).tube({{0,.447f,-.053f},{0,.447f,.053f}},.014f);
        q.with(brass).lathe({{.062f,.28f},{.064f,.307f},{.048f,.312f}},16);
        q.with(tin).lathe({{.053f,.379f},{.05f,.387f},{0,.394f}},16);
        for(int i=0;i<5;++i) {
            float y=.314f+i*.013f;
            q.with(iron).lathe({{.055f,y},{.055f,y+.002f}},16);
        }
    } else if(part==Lens) {
        q.with({0xffffff,.2f,0,LIT}).lathe({{.052f,.301f},{.052f,.381f},{0,.388f}},20);
    } else if(part==Halo) {
        q.with({0xffffff,.2f,0,LAMP}).sheet(-1,-1,1,1,0);
    } else if(part==Crank) {
        q.with(brass).tube({{0,0,0},{-.11f,0,0},{-.11f,.18f,0},{-.22f,.18f,0}},.02f);
        q.with(black).tube({{-.15f,.18f,0},{-.25f,.18f,0}},.031f);
    } else if(part==Barrow) {
        q.with(green).round({-.42f,.26f,-.3f},{.42f,.5f,.3f},.04f);
        for(float side:{-1.f,1.f}) {
            q.put(move({side*.42f,.235f,0})*rz(-pi/2)).with(black).lathe({{0,-.055f},{.205f,-.055f},{.235f,-.03f},{.235f,.03f},{.205f,.055f},{0,.055f}},24);
            q.with(tin).lathe({{0,-.07f},{.12f,-.07f},{.12f,.07f},{0,.07f}},16);
        }
        q.put({}).with(iron).tube({{-.32f,.405f,0},{-.32f,.97f,-.5f},{.32f,.97f,-.5f},{.32f,.405f,0}},.023f);
        q.with(tin).lathe({{.072f,.48f},{.072f,.83f},{.26f,.87f}},16);
        q.with(green).round({-.46f,.82f,-.22f},{.46f,1.13f,.24f},.046f);
        for(int i=-1;i<=1;++i) q.put(move({i*.285f,.975f,0})*rx(pi/2)).with(iron).lathe({{.14f,.22f},{.14f,.37f},{.126f,.37f},{.126f,.23f}},24);
    } else if(part==Shed) {
        // An eight metre Nissen hut. Its flutes follow the arch.
        auto curve=[](float a,float z,float r) { return V3{r*cosf(a),.25f+r*sinf(a),z}; };
        for(int j=0;j<32;++j) {
            const float a=j*pi/32,b=a+pi/32;
            for(int k=0;k<128;++k) {
                float z=k/16.f-4,r=k%2?2.49f:2.53f;
                q.with({k%9?0x72766bU:0x6e5d4cU,.58f,.46f}).quad(curve(a,z,r),curve(b,z,r),curve(b,z+.0625f,5.02f-r),curve(a,z+.0625f,5.02f-r));
            }
            for(float z:{-4.f,4.f}) {
                auto p=curve(a,z,2.5f),v=curve(b,z,2.5f);
                q.with(j%2?green:Paint{0x515942}).quad(p,v,{v.x,z>0 && fabsf(v.x)<1.24f?2.11f:-.5f,z},{p.x,z>0 && fabsf(p.x)<1.24f?2.11f:-.5f,z});
            }
        }
        for(float side:{-1.f,1.f}) {
            float x=side*2.5f;
            q.with(iron).box({x-.09f,-.65f,-4},{x+.09f,.32f,4});
            x=side*1.23f;
            q.with(oak).box({x-.085f,-.4f,3.91f},{x+.085f,2.19f,4.11f});
        }
        q.with(oak).box({-1.3f,2.07f,3.9f},{1.3f,2.23f,4.12f});
        for(int k=0;k<6;++k) {
            std::vector<V3> rib;
            for(int i=0;i<=32;++i) rib.push_back(curve(i*pi/32,-3.98f+k*1.59f,2.46f));
            q.with(iron).tube(rib,.044f);
        }
        for(int k=0;k<175;++k) {
            float x=k%2?2.62f:-2.62f,z=rand01()*8-4,h=rand01()*1.7f;
            V3 tip{x+rand01()*.55f-.27f,h,z};
            q.with({0x483425}).tube({{x,-.4f,z},tip},.01f,4);
            for(int j=0;j<15;++j) {
                V3 a=tip+V3{rand01()*.55f-.27f,rand01()*.5f-.25f,rand01()*.45f-.21f};
                q.with({j%2?0x565d30U:0x354725U}).quad(a,a+V3{.07f,.11f,.018f},a+V3{.14f,.14f,.08f},a+V3{.08f,.03f,.08f});
            }
        }
        Mat motor=move(crank-hut);
        q.put(motor).with(iron).box({-.47f,-.36f,-.42f},{.47f,.48f,.42f});
        q.with(green).round({-.37f,.46f,-.36f},{.37f,1.1f,.36f},.055f);
        q.with(brass).round({-.42f,1.09f,-.42f},{.42f,1.24f,.42f},.045f);
        for(int i=-6;i<=6;++i) q.with(black).box({i*.047f-.009f,.56f,.36f},{i*.047f+.009f,1,.38f});
        q.with(iron).tube({{.35f,.98f,0},{.59f,.98f,0},{.59f,1.6f,0},{.59f,1.68f,-.14f}},.052f);
        q.put(move({crates.x-hut.x,ground(f,crates)-ground(f,hut),crates.z-hut.z}));
        for(int i=0;i<4;++i) {
            for(float z:{-.38f,.38f}) q.with(oak).box({-.83f,i*.12f,z-.027f},{.83f,i*.12f+.109f,z+.027f});
            for(float x:{-.8f,.8f}) q.with(oak).box({x-.035f,i*.12f,-.4f},{x+.035f,i*.12f+.109f,.4f});
        }
        q.with(black).box({-.8f,0,-.38f},{.8f,.32f,.38f});
    }
}
} }
