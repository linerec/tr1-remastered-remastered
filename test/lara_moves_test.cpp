// lara_moves_test [fixture.bin]. First exercise the no-file path, then the bank.
#define NOMINMAX
#include "../src/posture_play.h"
#include "lara_moves_rig.h"
#include <chrono>
#include <random>
#include <cmath>
#include <cstdlib>
#include <new>
#include <limits>

namespace trmod {
uint8_t* g_base=nullptr;
const wchar_t* module_dir() { return L"build"; }
int climb_frames() { return 110; }
void log(const char*,...) {}
void lara_hd_hands(int) {}
}
static size_t allocations=0;
void* operator new(size_t n) {
    ++allocations;
    if (void* p=std::malloc(n ? n : 1)) return p;
    throw std::bad_alloc();
}
void* operator new[](size_t n) { return ::operator new(n); }
void operator delete(void* p) noexcept { std::free(p); }
void operator delete[](void* p) noexcept { std::free(p); }
void operator delete(void* p,size_t) noexcept { std::free(p); }
void operator delete[](void* p,size_t) noexcept { std::free(p); }

using namespace trmod;
using namespace moves;
using namespace moves::detail;
namespace {
int bad=0;
#define CHECK(x) do { if (!(x) && ++bad<10) std::printf("FAIL line %d %s\n",__LINE__,#x); } while(0)
Pose rest() {
    Pose p{};
    for (int i=1;i<15;++i) p.j[i].p=p.j[parent[i]].p+measured.bone[i];
    return p;
}
float turn(const Pose& a,const Pose& b,int* index=nullptr) {
    float peak=0;
    for (int i=0;i<15;++i) {
        const Mat d=a.j[i].r.inv()*b.j[i].r;
        const float c=(d.x.x+d.y.y+d.z.z-1)*.5f;
        CHECK(std::isfinite(c) && std::isfinite(norm(b.j[i].p)));
        CHECK(std::fabs(dot(cross(d.x,d.y),d.z)-1)<.002f);
        if (i!=0 && i!=8 && i!=11)
            CHECK(std::fabs(norm(b.j[i].p-b.j[parent[i]].p)-norm(measured.bone[i]))<.15f);
        const float angle=std::acos(std::fmin(1.f,std::fmax(-1.f,c)))*180/street::pi;
        if (index && angle>peak) *index=i;
        peak=std::fmax(peak,angle);
    }
    return peak;
}
void set(float* p,V v) { p[0]=v.x; p[1]=v.y; p[2]=v.z; }

// Measure the finished pivots and orientations independently, including
// the rounding error in the actual file. X is projected because the measured
// shoulder-to-elbow and hip-to-knee offsets are not exactly on local Y.
V reject(V v,V axis) { return v-axis*dot(v,axis); }
float degrees(V a,V b) {
    return std::atan2(norm(cross(a,b)),dot(a,b))*180/street::pi;
}
struct Limits {
    int outside=0;
    float worst[5]{};
    void test(int k,float d,float limit) {
        worst[k]=std::fmax(worst[k],d);
        if (!(d<=limit)) {
            if (++outside<=3) std::printf("outside metric %d %.5f\n",k,d);
        }
    }
    void measure(const Pose& p) {
        const Mat chest=p.j[7].r;
        for (int i=0;i<4;++i) {
            const Joint* j=p.j+limb[i];
            const V u=unit(j[1].p-j[0].p), v=unit(j[2].p-j[1].p);
            const V axis=unit(j[2].p-j->p);
            const V x=unit(reject(j->r.x,u))*(i<2 ? 1.f : -1.f);
            const V plane=cross(u,v);
            CHECK(dot(plane,x)>0 && std::isfinite(dot(u,v)));
            test(i/2,degrees(plane,x),i<2 ? 5.4f : 2.f);
            if (i<2) {
                test(2,degrees(v,j[2].r.y),85);
                if (dot(axis,chest.y)>.62f && dot(axis,chest.z)<.55f)
                    test(3,degrees(reject(chest.z*(-1),axis),reject(u,axis)),95);
            } else test(4,degrees(reject(u,v),reject(j[2].r.z,v)),50);
        }
    }
    void report(const char* what,size_t count) const {
        std::printf("%zu %s: outside %d, max elbow %.4f knee %.4f wrist %.4f hanging %.4f toe %.4f deg\n",
                    count,what,outside,worst[0],worst[1],worst[2],worst[3],worst[4]);
        CHECK(!outside);
    }
};
void stress() {
    Limits packed,live;
    for (const auto& f:bank().frames) {
        Pose p{};
        for (int k=0;k<15;++k) {
            const auto q=f.q[k];
            using namespace street::blend_detail;
            p.j[k].r=quatToMat(normQuat({float(q[0]),float(q[1]),float(q[2]),float(q[3])}));
            if (k) p.j[k].p=p.j[parent[k]].p+p.j[parent[k]].r*measured.bone[k];
        }
        packed.measure(p);
    }
    packed.report("packed frames",bank().frames.size());
    std::mt19937 gen(1519);
    std::uniform_real_distribution<float> sample(-1,1);
    const auto pick=[&](){return sample(gen);};
    reset();
    const Pose base=rest();
    Pose last=base;
    const size_t start=allocations;
    for (int n=0;n<100000;++n) {
        Want w;
        w.move=Move(1+(n/17)%int(Land));
        w.phase=(1+pick())*.5f;
        w.yaw=pick()*street::pi;
        w.pitch=pick();
        w.roll=pick();
        w.normal[2]=-1;
        w.held=15;
        Pose p=base;
        for (int i=0;i<4;++i) {
            const int k=limb[i];
            const float length=norm(measured.bone[k+1])+norm(measured.bone[k+2]);
            const V dir=unit(V{pick(),pick(),pick()});
            set(i<2 ? w.hand[i] : w.foot[i-2],p.j[k].p+dir*(length*(1+pick())));
        }
        want(w);
        CHECK(tick(measured,p,{},0));
        turn(last,p);
        live.measure(p);
        last=p;
    }
    CHECK(allocations==start);
    live.report("sets of four random goals",100000);
    reset();
}

void adapter() {
    // Fake only the fields read by draw(). Supply the two native slots from
    // algorithmic IK on the measured tree. No game data or joint keys.
    using namespace tr1;
    static uint8_t image[0x510000], item[ITEM_STRIDE];
    g_base=image;
    *reinterpret_cast<uint8_t**>(image+RVA_LARA_ITEM_PTR)=item;
    int32_t bones[14][4]{};
    for (int k=1;k<15;++k) {
        const V v=measured.bone[k];
        bones[k-1][1]=int32_t(v.x);
        bones[k-1][2]=int32_t(v.y);
        bones[k-1][3]=int32_t(v.z);
    }
    *reinterpret_cast<int32_t**>(image+RVA_BONES_PTR)=bones[0];
    home_draw::field(image+RVA_OBJECTS,OBJECT_NMESHES)=15;
    static uint8_t anim[130][ANIM_STRIDE];
    *reinterpret_cast<uint8_t**>(image+RVA_ANIMS_PTR)=anim[0];
    street::Frame native{};
    native.n=15;
    Pose p=rest();
    Want w;
    w.move=WallIdle;
    w.held=1;
    set(w.hand[0],p.j[11].p+measured.bone[11]);
    for (int t=0;t<12;++t) {
        p=rest();
        want(w);
        tick(measured,p,{},0);
    }
    for (int k=0;k<15;++k)
        native.rot[k]=street::encode(k ? p.j[parent[k]].r.inv()*p.j[k].r : p.j[k].r);
    for (int slot:{96,111}) {
        *reinterpret_cast<street::Frame**>(anim[slot])=&native;
        anim[slot][8]=1;
    }
    const Pose idle=rest();
    int32_t raw[15][12]{};
    for (int k=0;k<15;++k) {
        const auto v=idle.j[k].p;
        raw[k][0]=raw[k][5]=raw[k][10]=16384;
        raw[k][3]=int32_t(v.x*16384);
        raw[k][7]=int32_t(v.y*16384);
        raw[k][11]=int32_t(v.z*16384);
    }
    auto& clock=*reinterpret_cast<uint32_t*>(image+RVA_LEVEL_TIMER);
    auto m=item+ITEM_JOINT_MATRICES;
    for (Move move:{LedgeIdle,WallMove}) {
        reset();
        Want req;
        req.move=move;
        for (int t=0;t<18;++t) {
            ++clock;
            memcpy(m,raw,sizeof raw);
            if (t<12) want(req);
            moves::draw(item);
            if (t==11) {
                Pose held;
                CHECK(posture::read(item,held.j));
                CHECK(norm(held.j[13].p-idle.j[13].p)>50);
                const float phase=tells().phase;
                CHECK(phase>0);
                int32_t copy[15][12];
                memcpy(copy,m,sizeof copy);
                memcpy(m,raw,sizeof raw);
                moves::draw(item);
                CHECK(tells().phase==phase && memcmp(copy,m,sizeof copy)==0);
            }
        }
        CHECK(!memcmp(m,raw,sizeof raw));
        for (int i=0;i<int(ITEM_JOINT_MATRICES);++i) CHECK(item[i]==0);
    }
    reset();
    g_base=nullptr;
}
void handBack(Pose last,const Pose& idle,V origin,const char* where,float& peak) {
    float largest=0;
    int joint=-1, when=0;
    bool on=true;
    for (int i=1;on;++i) {
        Pose out=idle;
        on=tick(measured,out,origin,0);
        CHECK(on ? i<16 : i>=6);
        const float step=turn(last,out,&joint);
        if (step>largest) {
            largest=step;
            when=i;
        }
        if (step>30.01f) std::printf("%s: tick %d joint %d %.4f degrees\n",where,i,joint,step);
        last=out;
    }
    CHECK(turn(last,idle)<.01f);
    CHECK(largest<=30.01f);
    std::printf("%s exit %.4f deg on tick %d\n",where,largest,when);
    peak=std::fmax(peak,largest);
}

// Same marks and offsets as hook.cpp, including two different ray heights.
// Move the origin with the controller for several cycles, then let go.
void lineStudy() {
    const Pose idle=rest();
    const Move movesToTry[]={WallStand,RopeClimb,WallRunL,WallRunR};
    const char* labels[]={"stand","haul","run left","run right"};
    for (int k=0;k<4;++k) {
        reset();
        Want w;
        w.move=movesToTry[k];
        w.held=15;
        w.normal[2]=-1;
        w.dir[0]=k==2 ? -1.f : k==3 ? 1.f : 0.f;
        V pos{};
        Pose last=idle;
        float gap=0, sole=0, knee=1000, lean=1000, peak=0;
        for (int n=0;n<180;++n) {
            pos={w.dir[0]*n*12,k==1 ? -n*45.f : 0.f,0};
            const V up=unit(V{w.dir[0]*150*std::sin(n*.08f),-720,110});
            set(w.body,pos);
            for (int i=0;i<2;++i) {
                set(w.hand[i],pos-V{0,298,0}+up*(i ? 6.f : 68.f));
                set(w.foot[i],pos+V{i ? 78.f : -78.f,i ? 286.f : 216.f,110});
            }
            want(w);
            Pose p=idle;
            CHECK(tick(measured,p,pos,0));
            peak=std::fmax(peak,turn(last,p));
            if (n>=18) {
                for (float d:tells().reach) gap=std::fmax(gap,d);
                for (int b:{3,6}) {
                    sole=std::fmax(sole,degrees(p.j[b].r.y,V{0,0,1}));
                    knee=std::fmin(knee,110-p.j[b-1].p.z);
                }
                lean=std::fmin(lean,p.j[7].r.y.z);
                CHECK(contact(p,0).y<contact(p,1).y);
            }
            last=p;
        }
        std::printf("%s: gap %.4f sole %.3f deg knee clearance %.2f lean %.3f peak %.3f\n",
            labels[k],gap,sole,knee,lean,peak);
        CHECK(gap<13 && knee>0 && sole<2 && lean>0);
        handBack(last,idle,pos,labels[k],peak);
    }
    reset();
    Want push;
    push.move=WallPush;
    for (int t=0;t<48;++t) {
        Pose p=idle;
        want(push);
        CHECK(tick(measured,p,{},0));
    }
    CHECK(tells().done && tells().phase==1);
    reset();
}

void run() {
    lineStudy();
    reset();
    const V origin{480000,5000,306000};
    const Pose idle=rest();
    Pose last=idle;
    Want w;
    w.move=WallIdle;
    w.held=15;
    w.normal[2]=-1;
    // A flat plane from shoulder width. Vary the pelvis in level space.
    const float wall=norm(idle.j[8].p-idle.j[11].p);
    for (int i=0;i<4;++i) {
        const V start=idle.j[limb[i]].p;
        const float length=norm(measured.bone[limb[i]+1])+norm(measured.bone[limb[i]+2]);
        set(i<2 ? w.hand[i] : w.foot[i-2],origin+V{start.x,start.y+length*(i<2 ? -.44f : .6f),wall});
    }
    float peak=0, gap[2]{}, drift=0;
    unsigned plants=0;
    set(w.body,origin);
    want(w);
    tick(measured,last,origin,0);
    const size_t before=allocations;
    for (int t=1;t<=360;++t) {
        w.move=t<90 ? WallIdle : t<210 ? WallMove : t<290 ? WallRest : LedgeIdle;
        w.dir[0]=std::sin(t*.05f);
        w.dir[1]=std::cos(t*.05f);
        w.tired=t/360.f;
        set(w.body,origin+V{10*std::sin(t*.12f),9*std::cos(t*.08f),0});
        Pose out=idle;
        want(w);
        CHECK(tick(measured,out,origin,0));
        peak=std::fmax(peak,turn(last,out));
        const Tells h=tells();
        plants+=h.plant!=0;
        if (t>=10) for (int i=0;i<4;++i) {
            gap[i/2]=std::fmax(gap[i/2],h.reach[i]);
            if (i<2) drift=std::fmax(drift,norm(contact(out,i)-contact(last,i)));
            CHECK(out.j[limb[i]+1].p.z<wall);
        }
        last=out;
    }
    CHECK(allocations==before);
    CHECK(gap[0]<13 && gap[1]<21 && drift<.2f);
    CHECK(plants>0 && plants<=4);
    handBack(last,idle,origin,"free wall",peak);
    last=idle;
    CHECK(peak<30.1f);
    w.move=Land;
    w.phase=1;
    w.hand[0][1]-=2000;
    want(w);
    tick(measured,last,origin,0);
    CHECK(tells().done && tells().phase==1 && tells().reach[0]>1000);
    w.body[1]=std::numeric_limits<float>::quiet_NaN();
    want(w);
    Pose safe=idle;
    tick(measured,safe,origin,0);
    turn(last,safe);
    reset();

    // A catch while her item turns, translates and crosses a cell boundary.
    // The two fixed points remain in level coordinates.
    Want grab;
    grab.move=Catch;
    grab.held=3;
    grab.normal[2]=-1;
    set(grab.body,origin);
    for (int i=0;i<2;++i) {
        const V q=idle.j[limb[i]].p;
        set(grab.hand[i],origin+V{q.x,q.y-wall,wall});
    }
    for (int t=0;t<60;++t) {
        Pose out=idle;
        const V pos=origin+V{float(t),0,0};
        grab.yaw=std::sin(t*.08f)*.3f;
        want(grab);
        CHECK(tick(measured,out,pos,grab.yaw));
        if (t>=12) CHECK(tells().reach[0]<.1f && tells().reach[1]<.1f);
    }
    CHECK(tells().done);
    reset();

    float jumps=0;
    last=idle;
    for (int m=WallIdle;m<=Land;++m) {
        Want request;
        request.move=Move(m);
        for (int t=0;t<=60;++t) {
            request.phase=t/60.f;
            request.dir[0]=std::sin(t*.11f);
            request.dir[1]=std::cos(t*.11f);
            Pose out=idle;
            want(request);
            CHECK(tick(measured,out,{},0));
            jumps=std::fmax(jumps,turn(last,out));
            CHECK(tells().phase==request.phase);
            last=out;
        }
    }
    CHECK(jumps<30.1f);
    reset();
    w.move=WallMove;
    w.phase=-1;
    w.hand[0][1]+=2000;
    set(w.body,origin);
    const auto start=std::chrono::steady_clock::now();
    const size_t base=allocations;
    for (int k=0;k<12000;++k) {
        Pose out=idle;
        want(w);
        tick(measured,out,origin,0);
    }
    const double us=std::chrono::duration<double,std::micro>(std::chrono::steady_clock::now()-start).count()/12000;
    CHECK(allocations==base);
    std::printf("%zu clips: peak %.3f deg free %.3f deg, hand %.5f boot %.5f drift %.5f units, %u plant ticks, %.2f us, %zu allocations\n",
                bank().clips.size(),peak,jumps,gap[0],gap[1],drift,plants,us,allocations-base);
}
}

int main(int argc,char** argv) {
    adapter();
    run();
    if (argc>1) {
        FILE* f=nullptr;
        if (fopen_s(&f,argv[1],"rb") || !f) return 2;
        CHECK(bank().read(f));
        CHECK(!bank().read(f) && !bank().clips.empty());
        fclose(f);
        run();
        stress();
    }
    std::printf("RESULT %d failures\n",bad);
    return bad ? 1 : 0;
}
