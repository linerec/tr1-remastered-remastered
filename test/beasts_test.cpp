#include "../src/beasts_pose.h"
#include "../src/charge.h"
namespace sg=trmod::city::charge;
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>

using namespace trmod::city::beasts;
namespace {
#define CHECK(expr) do { if (!(expr)) { printf("failed at line %d: %s\n",__LINE__,#expr); std::exit(1); } } while (0)
int hurts=0, last=0, buttons=0, tickets=0, powerCuts=0, wind=0, smashed=0, stagger=0, clockTick=0;
bool rail=false;
float knock=0;
bool lights=false;
bool wall(const float* a,const float* b) {
    return (a[0]<0)!=(b[0]<0) || fabsf(b[0])>=12 || fabsf(b[2])>=14;
}
float floorAt(float,float,float) { return 0; }
void hurt(int p,const char*,const float*,const float* push) {
    ++hurts; last=p; knock=len(read(push));
}
void cue(const char* name,const float*) {
    if (!strcmp(name,"bt_button")) ++buttons;
    if (!strcmp(name,"bt_ticket")) ++tickets;
    if (!strcmp(name,"bt_blackout")) ++powerCuts;
    if (!strcmp(name,"bt_punch")) wind=clockTick;
    if (!strcmp(name,"bt_plate")) smashed=clockTick;
    if (!strcmp(name,"bt_stagger")) ++stagger;
}
bool lit(const float*) { return lights; }
Hooks opt;
World w;
void reset(const char* name="kc_shed") {
    sg::rack()={};
    enter(1,name);
    w={1,{-4,0,4},0,false,{},0,-10,1.f/30,wall,floorAt};
    hurts=last=buttons=0;
    lights=false;
    opt={hurt,cue,lit};
    hooks(opt);
}
void place(Kind k,int n,V at,float yaw=0) {
    const float p[]={at.x,at.y,at.z};
    wake(k,n,p,yaw);
}
void run(int n) { for (int i=0;i<n;++i) step(w); }
Body body() { Body b{}; CHECK(bodies(&b,1)==1); return b; }
bool fire(V from,V d) {
    const float p[]={from.x,from.y,from.z}, dir[]={d.x,d.y,d.z};
    return hit(p,dir,32,1);
}
void endurance(Kind kind) {
    reset(kind==Inspector?"kc_throat":"kc_shed");
    w.water=kind==Fish?2.f:-10.f;
    const char* names[]={"rat","coat","brolly","fish","inspector"};
    int samples=0;
    double us=0;
    using Clock=std::chrono::steady_clock;
    for (int tick=0;tick<9000;++tick) {
        if (!alive()) {
            for (int k=0;k<(kind==Brolly?9:1);++k)
                place(kind,1+k,{-3,kind==Fish?1.65f:kind==Brolly?6.f:0.f,float(k-4)});
        }
        w.her[0]=tick%540<180?4.f:-4.f;
        w.her[1]=kind==Fish?1.f:0.f;
        w.her[2]=6*sinf(.021f*tick);
        w.yaw=tick*.035f;
        w.light=tick%467<32;
        w.lampReach=tick%271<60?5.f:0.f;
        for (int j=0;j<3;++j) w.lamp[j]=w.her[j];
        w.lamp[1]+=1;
        Body before[limit],after[limit];
        const int n=bodies(before,limit);
        const auto start=Clock::now();
        step(w);
        us+=std::chrono::duration<double,std::micro>(Clock::now()-start).count();
        const int count=bodies(after,limit);
        for (int i=0;i<count;++i) {
            const V p=read(after[i].p);
            CHECK(std::isfinite(len(p)) && p.x<0 && p.x>-12 && fabsf(p.z)<14);
            if (kind==Coat && n==count && (w.light || len(p+up(1)-read(w.lamp))<w.lampReach))
                CHECK(len(read(before[i].p)-p)<.00001f);
            ++samples;
        }
        Picture frame;
        picture(frame);
        for (int i=0;i<frame.count;++i) {
            const Pose& q=frame.pose[i];
            CHECK(std::isfinite(q.yaw+q.time+q.phase+q.opening+q.pitch+q.age+q.hem[0]+q.cuff[1]));
            for (float lag:q.lag) CHECK(std::isfinite(lag));
            CHECK(std::isfinite(q.sniff) && q.act<kClips && q.before<kClips);
            for (V point:q.spine) CHECK(std::isfinite(len(point)));
        }
    }
    CHECK(samples>8000);
    printf("%s 9000 ticks %d bodies %.3f us/tick %d contacts\n",names[kind],samples,us/9000,hurts);
}
void inspector() {
    reset();
    w.yaw=pi;
    place(Inspector,1,{-4,0,-6});
    run(92);
    CHECK(!alive() && !hurts);
    reset();
    place(Inspector,2,{-4,0,-5});
    CHECK(!alive());
    reset("kc_throat");
    opt.rail=[](const float*) { return rail; };
    hooks(opt);
    place(Inspector,1,{-4,0,2});
    for (clockTick=1;clockTick<=24;++clockTick) step(w);
    CHECK(wind && smashed==wind+21 && hurts==1);
    Picture blow;
    picture(blow);
    CHECK(blow.pose[0].act==Punch);
    w.lamp[0]=-4; w.lamp[1]=2; w.lamp[2]=4; w.lampReach=5;
    for (int i=0;i<5;++i) {
        CHECK(fire({-4,2.22f,4},{0,0,-1}));
        step(w);
    }
    CHECK(stagger==1);
    for (int i=1;i<=3;++i) {
        rail=true;
        run(154);
        CHECK(rounds()==i);
        rail=false;
        run(3);
    }
    CHECK(!finished() && !tickets && powerCuts==3);
    opt.five=true;
    hooks(opt);
    run(180);
    CHECK(finished() && tickets==1 && !alive());
    w.light=true;
    run(40);
    CHECK(tickets==1);
}
void fish() {
    reset("kc_storm");
    w.water=2;
    w.her[1]=1.35f;
    place(Fish,1,{-4,1.8f,.2f});
    noise(w.her);
    run(29);
    CHECK(!hurts);
    w.yaw=pi;
    for (int i=0;i<300 && !hurts;++i) { noise(w.her); step(w); }
    float jaw[3];
    CHECK(last==250 && held(jaw));
    for (int i=0;i<3;++i)
        CHECK(fire(read(body().p)+up(2),up(-1)));
    CHECK(alive() && !held(jaw));
    run(60);
    CHECK(hurts==1);
    w.water=.35f;
    run(15);
    CHECK(!alive());
    w.water=2;
    run(5);
    CHECK(alive());
}
void umbrellas() {
    reset();
    for (int n=1;n<=12;++n) place(Brolly,n,{-4,6,2});
    CHECK(alive()==9);
    run(1);
    Picture roof;
    picture(roof);
    CHECK(roof.count==9+roost);
    for (int j=9;j<roof.count;++j) CHECK(roof.pose[j].extra==Folded);
    Body attacking[limit];
    CHECK(bodies(attacking,limit)==9);
    run(97);
    CHECK(hurts && last==60);
    calm(Brolly);
    place(Brolly,1,{-4,6,2});
    CHECK(fire({-4,5.7f,5},{0,0,-1}) && alive());
    CHECK(fire({-4,5.7f,5},{0,0,-1}) && !alive());
}
void rats() {
    reset();
    place(Rat,1,{-4,0,1});
    CHECK(alive()==12);
    run(90);
    CHECK(hurts && last==10);
    Body a[12];
    CHECK(bodies(a,12)==12);
    const V p=read(a[0].p);
    CHECK(fire(p+up(1),up(-1)) && alive()==11);
    w.lamp[0]=-4; w.lamp[1]=1; w.lamp[2]=4;
    w.lampReach=5;
    run(160);
    CHECK(!alive());
}
void pack() {
    reset();
    place(Rat,1,{-4,0,2});
    place(Rat,2,{-5,0,2});
    CHECK(alive()==14);
    int count=0, previous=-30;
    for (int tick=0;tick<180;++tick) {
        step(w);
        if (hurts==count) continue;
        CHECK(hurts==count+1 && last==10 && tick-previous>=15);
        previous=tick;
        ++count;
    }
    CHECK(count>=2 && count<=12);
    printf("14 rats, %d bites in 6 seconds\n",count);
    signal(w.her);
    CHECK(!alive());
    step(w);
    Picture roll;
    picture(roll);
    CHECK(roll.count && roll.pose[0].roll>0);
    run(210);
    CHECK(hurts==count && !alive());

    reset();
    w.her[1]=.35f;
    w.floor=[](float,float,float z) { return z>=3.4f?.35f:0.f; };
    place(Rat,1,{-4,0,2});
    for (int tick=0;tick<269;++tick) {
        step(w);
        Body a[14];
        const int n=bodies(a,14);
        CHECK(n==12);
        for (int i=0;i<n;++i) CHECK(a[i].p[1]==0 && a[i].p[2]<3.4f);
    }
    step(w);
    CHECK(!hurts && !alive());

    reset();
    place(Rat,1,{-4,0,-5});
    auto& tin=sg::rack().tins[0];
    tin.p=read(w.her);
    tin.age=sg::fuse;
    signal(w.her);
    CHECK(alive()==12);
    float closest=9;
    for (int tick=0;tick<sg::burn;++tick) {
        step(w);
        Body a[14];
        const int n=bodies(a,14);
        for (int i=0;i<n;++i) {
            const float d=len(flat(read(a[i].p)-tin.p));
            CHECK(d>=sg::radius);
            closest=std::min(closest,d);
        }
    }
    CHECK(closest<4.7f && !hurts);
    reset();
    place(Rat,1,{-4,0,-5});
    run(1);
    for (int i=1;i<=420;++i) {
        w.her[0]=-4+2*sinf(i*.05f);
        w.her[2]=4+2*cosf(i*.05f);
        step(w);
    }
    CHECK(!alive());
}
void signals() {
    const auto floor=[](V p,V q) {
        return q.y<0?sg::Contact{p.y/(p.y-q.y),up(1)}:sg::Contact{};
    };
    sg::Tin tin;
    tin.cast({0,1.4f,0},{0,0,7});
    int flashes=0, red=0;
    for (int t=1;t<=453;++t) {
        if (tin.step(floor)) { CHECK(t==33); ++flashes; }
        if (tin.red()) ++red;
    }
    CHECK(red==420 && flashes==1 && tin.still && tin.strikes==2);
    CHECK(fabsf(tin.p.z-7)<.35f);
    printf("skip %.2f m, %d flashes, %d red ticks\n",tin.p.z,flashes,red);
    tin.cast({0,1.4f,0},{0,0,7});
    for (int t=0;t<45;++t) tin.step([&](V p,V q) {
        return q.z>2?sg::Contact{(2-p.z)/(q.z-p.z),{0,0,-1}}:floor(p,q);
    });
    CHECK(tin.still && tin.strikes==2 && tin.p.z<1.9f);

    reset();
    place(Brolly,1,{-4,4,3});
    place(Coat,1,{-4,0,1});
    auto& light=sg::rack().tins[0];
    light.p=read(w.her);
    light.age=sg::fuse;
    signal(w.her);
    run(320);
    CHECK(!alive() && buttons==1);
    light.age=-1;
    run(32);
    CHECK(alive()==1 && body().kind==Coat);
    reset("kc_storm");
    w.water=2;
    w.her[1]=1;
    w.yaw=pi;
    place(Fish,1,{-4,1.8f,2});
    run(1);
    signal(w.her);
    for (int i=0;i<300;++i) { noise(w.her); step(w); }
    CHECK(alive() && !hurts);
    reset("kc_throat");
    place(Inspector,1,{-4,0,-4});
    signal(w.her);
    run(60);
    signal(w.her);
    run(30);
    CHECK(body().p[2]==-4 && !rounds());
    run(20);
    CHECK(body().p[2]>-4 && !rounds());
    reset();
    opt.quiet=true;
    hooks(opt);
    place(Rat,1,{-4,0,3});
    signal(w.her);
    run(60);
    CHECK(!hurts);
}
void coats() {
    reset("kc_halt");
    place(Coat,3,{-4,0,1});
    w.yaw=pi;
    run(33);
    CHECK(body().height<.3f && body().p[1]>.48f && body().p[2]<.45f);
    CHECK(fire({-4,.6f,4},{0,0,-1}));
    run(3);
    CHECK(body().height<.3f);
    w.yaw=0;
    run(18);
    CHECK(body().height>1.8f && body().p[1]==0 && body().p[2]==1);
    reset();
    place(Coat,3,{-4,0,1});
    w.yaw=pi;
    run(100);
    CHECK(body().p[2]==1);
    w.yaw=0;
    run(31);
    const float z=body().p[2];
    CHECK(z>1.6f && z<1.9f);
    w.lamp[0]=-4; w.lamp[1]=1; w.lamp[2]=4;
    w.lampReach=5;
    run(60);
    CHECK(body().p[2]==z);
    w.lampReach=0; lights=true;
    run(30);
    CHECK(body().p[2]==z);
    lights=false;
    run(70);
    CHECK(hurts==1 && last==120 && knock>.7f);
    CHECK(!fire({4,1,body().p[2]},{-1,0,0}));
    for (int i=0;i<6;++i) CHECK(fire({-4,1,5},{0,0,-1}));
    CHECK(!alive());
    w.her[2]=8;
    run(310);
    CHECK(buttons==1 && alive());
    for (int i=0;i<6;++i) CHECK(fire({-4,1,8},{0,0,-1}));
    run(400);
    CHECK(buttons==2 && !alive());
}
}

int main() {
    signals(); pack(); coats(); rats(); umbrellas(); fish(); inspector();
    for (Kind k:{Coat,Rat,Brolly,Fish,Inspector}) endurance(k);
    leave();
    CHECK(!alive() && !facing());
    puts("beasts ok");
}
