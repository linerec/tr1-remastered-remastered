// The riveted transport. The only lights on the aircraft are behind the windscreen.
namespace trmod::seaplane::model {
using namespace kit;
constexpr float pi=3.14159265f, engine=3.4f, shaft=4.1f, nose=3.15f, prop=1.56f;
constexpr Paint alloy{0x818b92,.37f,.74f}, edge{0xb6c0c5,.24f,.87f}, seam{0x475158,.39f,.69f},
    black{0x191e23,.62f}, belly{0x38444b,.33f,.47f}, worn{0x9e7548,.63f}, deck{0x715443,.65f},
    warm{0xee8035,.56f,0,LIT}, window{0x5689b2,.17f,.78f,GLASS}, red{0xff1906,.3f,0,LIT};
enum Part { HullSkin, Door, Blade, Disc, Launch, Crate, Lorry, Smack, Glass, Count };
void hull(Mesh& q,bool panes) {
    // Width, bottom and crown at each frame. Port opening between frames 3 and 4.
    constexpr Section stations[]={
        {-7.88f,.055f,3.27f,3.66f},{-6,.34f,3.02f,3.88f},{-4.24f,.77f,2.37f,4.03f},
        {-3.1f,1.03f,1.97f,4.07f},{-1.53f,1.03f,1.97f,4.12f},{-.35f,1.03f,1.97f,4.12f},
        {1.14f,1.03f,1.97f,4.12f},{2.31f,1.01f,1.99f,4.12f},{3.08f,.99f,2.03f,4.05f},
        {3.92f,.88f,2.12f,3.39f},{4.54f,.75f,2.26f,3.29f},{4.94f,.53f,2.39f,3.21f},
        {5.19f,.28f,2.55f,3.05f},{5.27f,.018f,2.75f,2.86f}};
    constexpr float section[][2]={{0,0},{.48f,.026f},{.76f,.076f},{.94f,.146f},{1,.24f},
        {1,.43f},{1,.59f},{.97f,.854f},{.81f,.946f},{.54f,.99f},{0,1}};
    for(float k:{-1.f,1.f}) {
        auto point=[&](int i,int j) {
            const auto& a=stations[i];
            return V3{k*a.width*section[j][0],a.keel+(a.crown-a.keel)*section[j][1],a.z};
        };
        for(int i=0;i<13;++i) for(int j=0;j<10;++j) {
            if(i==3 && k<0 && j>=3 && j<7) continue;
            bool screen=(i==8 && j>=6) || (i==7 && j==6);
            if(screen!=panes) continue;
            V3 a=point(i,j),b=point(i+1,j),c=point(i+1,j+1),d=point(i,j+1);
            q.with(screen?window:j<2?belly:j==2?seam:alloy);
            auto vertex=[&](int s,int h) {
                auto prev=point(s,h>0?h-1:0),next=point(s,h<10?h+1:10);
                auto aft=point(s>0?s-1:0,h),fore=point(s<13?s+1:13,h);
                return q.vertex(point(s,h),cross(fore-aft,next-prev)*k);
            };
            if(screen || (i==8 && j==5)) q.quad(a,b,c,d);
            else q.face(vertex(i,j),vertex(i+1,j),vertex(i+1,j+1),vertex(i,j+1));
            if(screen) continue;
            if(j==3 || j==6 || j==8) q.with(seam).tube({a,b},.009f,5);
            if(i>0 && i<12) q.with(seam).tube({a,d},.006f,5);
            if(i>=4 && i<=7 && j==4) for(int r=0;r<12;++r) {
                V3 p=lerp(a,b,r/12.f),e{.008f,.009f,.009f};
                q.with(edge).box(p-e,p+e);
            }
        }
        if(panes) continue;
        for(int j:{6,8,10}) q.with(edge).tube({point(8,j),point(9,j)},.033f);
        for(int i:{7,8,9}) for(int j=6;j<10;++j)
            q.with(seam).tube({point(i,j),point(i,j+1)},.031f);
        q.with(edge).tube({point(7,6),point(8,6)},.027f);
        q.with(seam).tube({point(8,6),point(9,6),point(9,7)},.032f);
        q.with(seam).tube({{k*.13f,3.39f,3.92f},{k*.49f,3.62f,3.59f}},.016f);
        // Warm instrument glow behind two dark coats, caps and headsets.
        float x=.44f*k;
        q.with(warm).box({-.97f,3,2.21f},{.97f,3.94f,2.26f});
        q.with(black).round({x-.24f,2.76f,2.43f},{x+.24f,3.42f,2.86f},.14f)
            .round({x-.142f,3.37f,2.65f},{x+.142f,3.76f,2.99f},.127f)
            .round({x-.163f,3.69f,2.6f},{x+.163f,3.8f,3.07f},.05f);
        q.with(seam).tube({{x+.14f*k,3.55f,2.79f},{x+.18f*k,3.55f,2.79f}},.083f);
        q.with(black).tube({{x+.16f*k,3.32f,2.68f},{x+.2f*k,3.11f,3.12f},{x,3.18f,3.45f}},.089f);
        q.with(warm).box({-.82f,3.06f,3.41f},{.82f,3.19f,3.73f});
        q.with(black).box({-.94f,2.99f,3.4f},{.94f,3.14f,3.76f});
        // A small stencilled 17, in the aft bay.
        q.put(move({k*1.037f,3.13f,-.98f})*ry(k*pi*.5f));
        q.with({0xd8dcd7,.63f,.11f}).sheet(-.126f,-.16f,-.087f,.16f,0).sheet(-.163f,.114f,-.093f,.16f,0)
            .sheet(-.03f,.114f,.147f,.16f,0).quad({0,-.16f,0},{.043f,-.16f,0},{.147f,.12f,0},{.104f,.12f,0});
        q.put({});
    }
    if(panes) return;
    q.with(alloy).round({-.053f,2.72f,5.25f},{.053f,2.875f,5.28f},.012f);
    q.with(black).box({-.96f,2.18f,-3.17f},{.96f,2.26f,2.3f});
    for(float z:{-3.1f,-1.53f}) q.with(edge).tube({{-1,2.25f,z},{-1.04f,3.8f,z}},.041f);
    q.with(edge).tube({{-1,2.26f,-3.1f},{-1,2.26f,-1.53f}},.043f);
}
void wing(Mesh& q,float side) {
    Mat m=scale(side,1,1);
    auto foil=[](float u,float a) {
        float tip=fmaxf(0,(u-.91f)/.09f);
        float round=sqrtf(fmaxf(.0001f,1-tip*tip));
        return V3{span*u,4.14f+.31f*u+round*((.21f-.085f*u)*sinf(a)+.049f*cosf(a)),
            .73f-.27f*u+round*(1.47f-.49f*u*u)*cosf(a)};
    };
    q.put(m);
    for(int j=0;j<18;++j) for(int i=0;i<26;++i) {
        auto cut=[](int n){return n<=12?n*.075f:.9f+.1f*sinf((n-12)*pi/12);};
        float u=cut(j),v=cut(j+1),a=i*pi/13,b=(i+1)*pi/13;
        q.with(i==0 || i==25?edge:i==13?seam:alloy).quad(foil(u,a),foil(u,b),foil(v,b),foil(v,a));
        if(j<=12) q.with(seam).tube({foil(u,a),foil(u,b)},.006f,5);
    }
    q.with(alloy).quad({0,3.61f,-7.91f},{3.03f,3.73f,-7.87f},{2.92f,3.73f,-6.87f},{0,3.61f,-6.1f});
    q.with(edge).tube({{0,3.61f,-6.1f},{2.92f,3.73f,-6.87f},{3.03f,3.73f,-7.87f}},.047f);
    q.with(alloy).quad({.054f,3.4f,-7.82f},{.042f,5.81f,-7.79f},{.042f,5.81f,-6.87f},{.054f,3.4f,-5.53f});
    q.with(edge).tube({{.035f,3.34f,-7.84f},{.035f,5.74f,-7.81f},{.035f,5.94f,-7.61f},
        {.035f,5.94f,-7.09f},{.035f,5.78f,-6.83f},{.035f,3.52f,-5.56f}},.088f);
    Mat axis=m*move({engine,shaft,0});
    q.put(axis*rx(pi/2)).with(alloy).lathe({{.03f,-1},{.42f,.28f},{.72f,1.59f},{.728f,2.43f},
        {.688f,2.64f},{.603f,2.71f},{.54f,2.67f},{.54f,2.49f}},36);
    q.with(seam).lathe({{.707f,1.82f},{.739f,1.84f},{.739f,1.91f},{.706f,1.92f}},36);
    q.with(edge).lathe({{.73f,2.42f},{.698f,2.65f},{.604f,2.724f},{.536f,2.67f}},36);
    q.with(black).lathe({{.59f,2.49f},{0,2.49f}},32);
    for(int j=0;j<9;++j) {
        q.put(axis*rz(2*pi*j/9)*move({0,0,2.615f}));
        q.with(belly).lathe({{.075f,.15f},{.109f,.29f},{.112f,.5f},{.075f,.545f}},9);
        for(int l=0;l<5;++l) q.with(seam).lathe({{.116f,.31f+l*.04f},{.116f,.325f+l*.04f}},9);
        q.with(edge).tube({{0,.18f,.1f},{.059f,.459f,.11f}},.015f);
    }
    q.put(axis*rx(pi/2)).with(seam).lathe({{.17f,2.54f},{.222f,2.74f},{.129f,3},{.127f,nose}},24);
    q.with(edge).lathe({{.17f,nose-.09f},{.2f,nose},{.15f,nose+.19f},{.07f,nose+.28f},{0,nose+.294f}},24);
    q.put(m).with(belly).tube({{engine+.49f,3.69f,1.62f},{engine+.66f,3.52f,1.35f},{engine+.66f,3.52f,.82f}},.125f);
}
void pontoon(Mesh& q,float side) {
    Mat m=scale(side,1,1);
    q.put(m*move({track,0,0}));
    for(int i=1;i<8;++i) {
        Section a=floats[i-1],b=floats[i];
        for(float k:{-1.f,1.f}) {
            auto at=[&](Section s,float u,float h) {
                return V3{k*s.width*u,s.keel+(s.crown-s.keel)*h,s.z};
            };
            const float section[][2]={{0,0},{.92f,.19f},{1,.25f},{1,.9f},{.89f,1},{0,1}};
            for(int j=0;j<5;++j) {
                auto point=[&](Section s,int l){return at(s,section[l][0],section[l][1]);};
                q.with(j==0?belly:j==1?seam:j==3?edge:alloy).quad(point(a,j),point(a,j+1),point(b,j+1),point(b,j));
                if(i==1) q.with(seam).quad(point(a,j),point(a,j+1),at(a,0,1),at(a,0,0));
            }
            q.with(edge).tube({at(a,1,.87f),at(b,1,.87f)},.018f,6);
            q.with(seam).tube({at(a,1,.25f),at(a,1,.91f)},.011f,6);
            if(i!=3) for(int j=0;j<int((b.z-a.z)*9);++j) {
                V3 p=lerp(at(a,1,.8f),at(b,1,.8f),j/((b.z-a.z)*9)),e{.012f,.013f,.013f};
                q.with(edge).box(p-e,p+e);
            }
        }
    }
    q.with(black).box({.26f,top,-1.78f},{.5f,top+.016f,1.93f});
    for(int j=-17;j<=19;++j) q.with(edge).box({.27f,top+.016f,j*.1f},{.49f,top+.021f,j*.1f+.018f});
    q.with(seam).tube({{0,.6f,-4.59f},{0,.88f,-4.55f},{0,.88f,-4.28f},{0,.61f,-4.24f}},.026f);
    q.put(m);
    for(float z:{-1.81f,2.02f}) {
        q.with(seam).tube({{0,.52f,z},{track,.52f,z}},.071f);
        q.with(edge).tube({{track,.69f,z},{.82f,2.36f,z*.74f}},.091f,12);
        q.with(alloy).tube({{track,.69f,z},{4.98f,4.23f,z*.44f+.55f}},.102f,14);
        q.with(seam).tube({{track,.69f,z},{.81f,2.29f,-.46f*z}},.039f);
        q.with(edge).tube({{track,.75f,z},{track+.48f,1.35f,z*.84f+.08f}},.119f);
        q.with(seam).round({track-.22f,.68f,z-.22f},{track+.23f,.88f,z+.22f},.073f);
        q.with(edge).tube({{track+.16f,.81f,z},{track+.26f,.81f,z}},.064f);
        q.with(edge).tube({{track+.14f,.92f,z},{grip,rail,z},{1,rail,z}},.049f);
    }
    q.with(edge).tube({{grip,rail,-1.81f},{grip,rail,2.02f}},.033f,12);
    for(float z:{-1.68f,-1.55f,1.73f,1.87f})
        q.with(seam).tube({{grip,rail,z},{grip,rail,z+.038f}},.041f);
    q.put({});
}
void lighter(Mesh& q,bool fishing) {
    float w=fishing?1.85f:launchBeam, l=fishing?6.f:launchLength;
    float y=fishing?1.36f:.7f;
    for(float k:{-1.f,1.f}) {
        q.put(scale(k,1,1));
        auto at=[&](float f,float h) {
            return V3{w*fminf(1,1.42f-1.42f*fmaxf(0,f)*f*f*f)*(.76f+.24f*h),-.43f+h*(y+.43f+.26f*f*f),l*f};
        };
        for(int j=-10;j<10;++j) {
            float a=j*.1f,b=a+.1f;
            V3 u=at(a,1),v=at(b,1);
            q.with(fishing?deck:belly).quad(at(a,0),at(b,0),v,u);
            q.with(edge).tube({u,v},.043f,6);
            if(j%4==0) q.with(black).tube({u,u-V3{0,.52f,0}},.143f);
        }
        q.with(deck).quad({0,y,-l},{w,y,-l},{w,y,l*.74f},{0,y,l*.74f});
        q.with(seam).quad({0,y,l*.74f},{w,y,l*.74f},at(1,1),{0,y+.22f,l});
    }
    q.put({}).with(belly).box({-w,-.38f,-l-.06f},{w,y+.11f,-l});
    if(fishing) {
        q.with(alloy).round({-1.49f,y,-3.4f},{1.49f,y+2.34f,-.2f},.14f);
        q.with(warm).box({-1.51f,y+1.42f,-3.41f},{1.51f,y+2.1f,-.18f});
        q.with(black).box({-1.62f,y+2.32f,-3.49f},{1.62f,y+2.42f,0});
        q.with(deck).tube({{0,y,1.6f},{0,8,1.6f}},.092f);
        for(float k:{-1.f,1.f}) q.with(black).tube({{k*1.77f,y,0},{0,7.86f,1.6f},{0,y+.19f,5.74f}},.025f);
    } else {
        q.with(deck).box({-1.22f,y,-.34f},{1.22f,1.47f,.34f});
        for(float z:{-.32f,.32f}) q.with(edge).tube({{-1.28f,1.49f,z},{1.28f,1.49f,z}},.028f);
    }
}
void make(Mesh& q,Part part) {
    q.put({});
    if(part==HullSkin) {
        hull(q,false);
        for(float k:{-1.f,1.f}) { wing(q,k); pontoon(q,k); }
    }
    if(part==Glass) hull(q,true);
    if(part==Blade) for(float k:{0.f,pi}) {
        q.put(rz(k)*ry(.23f)).with(black).plate(-.093f,.13f,.093f,prop,-.021f,.021f,.092f,.015f,3,true);
        q.with(edge).plate(-.093f,prop-.142f,.093f,prop,-.022f,.022f,.064f,.005f,3,true);
    }
    if(part==Disc) q.with({0x8d9195,.35f,.15f,SCREEN}).sheet(-prop,-prop,prop,prop,0);
    if(part==Door) {
        q.with(alloy).round({-1.106f,2.25f,-3.1f},{-.998f,3.8f,-1.53f},.04f);
        q.with(seam).tube({{-1.125f,2.81f,-1.79f},{-1.16f,2.86f,-1.81f},{-1.16f,2.86f,-2.1f}},.023f);
        for(float y:{2.32f,3.72f}) q.with(edge).tube({{-1.12f,y,-3.08f},{-1.12f,y,-1.55f}},.017f);
    }
    if(part==Launch || part==Smack) lighter(q,part==Smack);
    if(part==Crate) {
        q.with(worn).box({-1.12f,0,-.26f},{1.12f,.44f,.26f});
        for(float x:{-.95f,0.f,.95f}) q.with(seam).box({x-.044f,-.009f,-.27f},{x+.044f,.451f,.27f});
        for(float z:{-.264f,.264f}) for(float y:{.04f,.36f})
            q.with(deck).box({-1.13f,y,z-.021f},{1.13f,y+.055f,z+.021f});
    }
    if(part==Lorry) {
        q.with(belly).round({-1.15f,.84f,-3.37f},{1.15f,3.47f,1.17f},.07f);
        q.with(seam).round({-1.1f,.54f,1.18f},{1.1f,2.81f,3.31f},.14f);
        q.with(black).box({-1.12f,1.79f,1.32f},{1.12f,2.53f,3.32f});
        q.box({-1,.54f,-3.4f},{1,1,2.8f});
        for(float k:{-1.f,1.f}) {
            q.with(red).box({k*.87f-.12f,.63f,-3.435f},{k*.87f+.12f,.8f,-3.398f});
            q.with(edge).tube({{k*.71f,.94f,-3.39f},{k*.71f,3.36f,-3.39f}},.027f);
            for(float z:{-2.f,2.33f}) {
                q.with(black).tube({{.81f*k,.49f,z},{1.18f*k,.49f,z}},.49f,18);
                q.with(seam).tube({{1.18f*k,.49f,z},{1.2f*k,.49f,z}},.25f,14);
            }
        }
    }
}
}
