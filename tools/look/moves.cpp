// Offline first attempts with the same stride, hurdle and hand control as bots.
// Include climb so WGRP is mapped just as in read_table(), even in test builds.
#define HER_TOYS
#include "toys.h"
#include "city_walls.h"
#include "city_climb.cpp"
#define main random_goals
#include "../bots.cpp"
#undef main
#include <map>
namespace cl=trmod::city::climb;
namespace ty=trmod::toys;
namespace {
constexpr float M=434;
ty::Table table;
FILE* report;
int failed=0,total=0;
const char* stages[]={"walk","run","jump","above"};
const char* kinds[]={"ledge","pipe","ladder","bar","line","awning","beam","rope"};
const char* machines[]={"chute","spring","lift","swing","tilt","spin","belt","soft","wind","break","switch","way"};
struct Attempt {
    P p;
    bool took=false,used=false,left=false;
    int hit=-1,ticks=0;
    void write(const char* src,int id,string kind,int flank,int mode,P a) {
        const char* verdict=!took?"miss":!used?"use":!left?"exit":"ok";
        ++total;
        failed+=!left || !used || !took;
        fprintf(report,"%s,%d,%s,%d,%s,%.5f,%.5f,%.3f,%s,%d,%d,%.5f,%.5f,%.3f\n",
            src,id,kind.c_str(),flank,stages[mode],a.x/1024,a.z/1024,a.y/M,verdict,ticks,hit,p.x/1024,p.z/1024,p.y/M);
    }
};
P mean(P a,P b) { return {(a.x+b.x)/2,(a.y+b.y)/2,(a.z+b.z)/2}; }
P scale(P a,float s) { return {a.x*s,a.y*s,a.z*s}; }
bool closeTo(P a,P b,float d) { return length(a,b)<=d && fabs(a.y-b.y)<=d; }
her::Body start(P p,P face,bool air) {
    her::Body b{};
    b.useStride=b.useOver=true;
    b.p=p; b.face=face; b.air=air; b.fall=air?22.f:0.f; b.peak=p.y;
    return b;
}
her::Keys input(P n,int mode,int j) {
    her::Keys k;
    k.x=n.x; k.z=n.z; k.slow=mode==0; k.jump=mode==2 && j==2;
    return k;
}
Attempt climb(const cl::Hold& h,int row,int mode,int flank) {
    bool vertical=h.kind==cl::Ladder || h.kind==cl::Pipe || h.kind==cl::Rope;
    bool beam=h.kind==cl::Beam,awning=h.kind==cl::Awning,line=h.kind==cl::Line;
    P n{h.nx,0,h.nz},axis=way(h.a,h.b);
    if(length(n,{})<.5f || h.kind==cl::Bar) n=length(axis,{})>.5f?side(axis):P{0,0,1};
    n=scale(n,float(flank));
    if(beam) n=scale(axis,float(-flank));
    if(line) n=scale(axis,-1);
    P target=beam?(flank>0?h.a:h.b):line || vertical?h.a:mean(h.a,h.b);
    P end=beam && flank<0?h.a:h.b;
    if(awning) target=shift(target,n,-h.room*.4f);
    bool air=mode==3;
    P p=shift(target,n,air?(beam||awning?0.f:135.f):mode==2?720.f:410.f);
    float hand=beam||awning?0.f:870.f;
    if(vertical) target.y=std::min(h.b.y,h.a.y+870);
    p.y=target.y-hand;
    if(air) p.y+=240;
    else {
        auto s=cp::under(p.x,p.y,p.z,beam||awning?110.f:vertical?200.f:420.f,20);
        p.y=s.y;
    }
    Attempt r{p};
    if(p.y<her::water-80 || p.y<target.y-2000 || !cp::space(p.x,p.y+6,p.z,750,94)) return r;
    auto b=start(p,scale(n,-1),air);
    int age=0,still=0;
    for(int j=0;j<(vertical?1300:beam||line?500:110);j++) {
        P drive=beam?way(b.p,end):scale(n,-1);
        if(air && !r.took && !beam && !awning) drive={};
        auto k=input(drive,mode,j);
        k.action=!beam && !awning && (!air || j>0) && (b.hands.held() || length(b.p,target)<340);
        if(mode==2 && !r.took && j<3) k.action=false;
        if(r.took) {
            ++age;
            k.slow=false; k.dash=vertical;
            if(h.kind==cl::Bar && age==16) k.jump=true;
            if(h.kind==cl::Ledge && (h.flags&cl::Hands)) {
                k.side=flank; k.up=0; k.roll=age>12;
            }
            if(vertical && !(h.flags&cl::Top) && b.hands.grip.at.y>=h.b.y-10 && age>6) k.roll=true;
            if(beam && r.used) drive=scale(n,-1),k.x=drive.x,k.z=drive.z;
        }
        P old=b.p;
        b.tick(world,k);
        still=closeTo(old,b.p,1)?still+1:0;
        r.ticks=j+1; r.p=b.p;
        auto& handhold=b.hands.grip;
        if(b.hands.held()) r.hit=handhold.row;
        if(beam) {
            cl::Grip g;
            if(!b.air && cl::surface(world.table,b.p,35,35,g,true) && g.row==row) r.took=true;
            if(r.took && closeTo(b.p,end,125)) r.used=true;
            if(r.used && (b.air || cl::distance(b.p,h)>100)) { r.left=true; break; }
        } else {
            if(b.hands.held() && (handhold.row==row ||
                (handhold.row<0 && handhold.h.kind==h.kind && cl::distance(handhold.at,h)<36))) r.took=true;
            if(r.took) {
                if(vertical) r.used|=handhold.at.y>=h.b.y-15 || b.p.y>=h.b.y-25;
                else if(line) r.used|=length(handhold.at,end)<125;
                else if(awning) r.used|=b.hands.launch;
                else if(h.kind==cl::Bar) r.used|=age>=15;
                else r.used|=(h.flags&cl::Hands)?age>=10:b.hands.move==cl::Pull || b.hands.move==cl::Vault;
                if(!b.hands.held() || (vertical && handhold.row>=0 && handhold.row!=row)) {
                    r.left=r.used && (!(h.flags&cl::Top) || b.hands.stand || b.p.y>=target.y-50);
                    break;
                }
            }
        }
        if(!r.took && (j>34 || b.hands.held() || b.p.y<target.y-2050 || still>8)) break;
        if(still>12 && (beam || b.hands.move==cl::Clinging)) break;
        if(r.took && !beam && !line && b.hands.age>50 && b.hands.move==cl::Hang) break;
    }
    return r;
}
void handles(bool ladders,int part,int parts) {
    int base=world.table.count;
    for(int i=part;i<base+cl::wall_grips.count;i+=parts) {
        cl::Hold h;
        auto& t=i<base?world.table:cl::wall_grips;
        int j=i<base?i:i-base;
        const char* source=i<base?"HOLD":"WGRP";
        if(!t.read(j,h)) { Attempt{}.write(source,j,"invalid",1,0,h.a); continue; }
        if(ladders!=(h.kind==cl::Ladder)) continue;
        bool both=h.kind==cl::Bar || h.kind==cl::Beam || (h.kind!=cl::Line && hypotf(h.nx,h.nz)<.5f);
        for(int flank=1;flank>=(both?-1:1);flank-=2) for(int k=0;k<4;k++)
            climb(h,i,k,flank).write(source,j,kinds[h.kind],flank,k,h.a);
    }
}
struct Platform { P a,b; float half,thick; unsigned flags,pad[3]; };
struct Entrance { P p; float deg,wide,high; unsigned kind,pad; };
Attempt crossWay(P a,P end,int mode,bool seat=false) {
    P d=way(a,end);
    auto f=cp::under(a.x,a.y,a.z,160,22);
    a.y=f.y;
    Attempt r{a};
    if(!cp::space(a.x,a.y+5,a.z,752,100)) return r;
    if(mode==3) a.y+=250;
    auto b=start(a,d,mode==3);
    int ticks=int(std::min(1200.f,length(a,end)/18+80)),stop=0;
    for(int j=0;j<ticks;j++) {
        P old=b.p;
        auto k=input(way(old,end),mode,j);
        b.tick(world,k);
        r.p=b.p; r.ticks=j+1;
        if(b.hit.kind) r.hit=b.hit.index;
        if(length(a,b.p)>100) r.took=true;
        if(closeTo(end,b.p,seat?180.f:148.f) && !b.air) {
            if(seat && !r.used) { r.used=true; end=a; end.y=f.y; }
            else { r.left=r.used=true; break; }
        }
        if(length(old,b.p)<2 && !b.air) ++stop; else stop=0;
        if(stop>9 || b.p.y<std::min(a.y,end.y)-700) break;
    }
    return r;
}
void walks(int part,int parts) {
    size_t n;
    auto p=city::file.get<Platform>("PLAT",n);
    for(int i=part;i<int(n);i+=parts) {
        auto a=p[i].a,b=p[i].b;
        if((p[i].flags&1024) || fabs(a.y-b.y)<1) continue;
        P d=way(a,b);
        for(int s:{1,-1}) for(int k=0;k<4;k++) {
            auto r=crossWay(shift(s>0?a:b,d,-s*160.f),shift(s>0?b:a,d,s*160.f),k);
            if(p[i].half<.45f*M) r.used=false;
            r.write("PLAT",i,"stair",s,k,a);
        }
    }
    auto doors=city::file.get<Entrance>("DOOR",n);
    for(int i=part;i<int(n);i+=parts) {
        float yaw=doors[i].deg*.01745329252f;
        P d{sinf(yaw),0,cosf(yaw)},a=doors[i].p;
        for(int s:{1,-1}) for(int k=0;k<4;k++) {
            auto r=crossWay(shift(a,d,-s*570.f),shift(a,d,s*570.f),k);
            if(doors[i].wide<.9f*M) r.used=false;
            r.write("DOOR",i,"door",s,k,a);
        }
    }
    for(int i=part;i<int(count);i+=parts) {
        const auto& t=props[i];
        auto& tag=nameOf(i);
        bool gate=tag=="greens_garden_gate" || tag=="greens_gate_open" || tag=="obj2_gate_wood_ajar" || tag=="obj2_gate_iron_ajar";
        if(t.reach<=0 || (!gate && !has(tag,{"bench","_seat"}))) continue;
        float yaw=t.yaw*.000095873799f;
        P d{sinf(yaw),0,-cosf(yaw)},a{t.p[0],t.p[1],t.p[2]};
        for(int s:{1,-1}) for(int k=0;k<4;k++) {
            P from=shift(a,d,gate?s*560.f:670.f);
            if(!gate) from=shift(from,side(d),s*340.f);
            auto r=crossWay(from,shift(a,d,gate?-s*560.f:290.f),k,!gate);
            r.write("THNG",i,tag,s,k,a);
        }
    }
}
#include "touch_toys.inl"
#include "touch_close.inl"
#include "touch_lanes.inl"
#include "touch_challenge.inl"
}
int main(int argc,char** argv) {
    if(argc!=6 || !openCity(argv[1])) { puts("FAIL"); return 2; }
    size_t n=0,c=0;
    auto s=city::file.get<char>("PNAM",n);
    for(size_t i=0;i<n;) { names.emplace_back(s+i,strnlen(s+i,n-i)); i+=names.back().size()+1; }
    props=city::file.get<city::Thing>("THNG",count);
    auto h=city::section("WGRP",n);
    auto cell=city::section("WGCL",c);
    if(!cl::wall_grips.bind(h,n,cell,c) || !world.table.count || !table.bind(city::section)) { puts("FAIL"); return 2; }
    cl::wall_base=world.table.rows;
    report=fopen(argv[2],"wb");
    int part=atoi(argv[4]),parts=atoi(argv[5]);
    if(!report || part<0 || part>=parts) { puts("FAIL"); return 2; }
    fputs("source,row,kind,side,approach,u,v,height,result,ticks,hit,end_u,end_v,end_height\n",report);
    string group=argv[3];
    if(group=="challenge") {
        bool ok=challenge();
        fclose(report); cp::close();
        puts(ok?"PASS":"FAIL"); return !ok;
    }
    if(group=="walk") walks(part,parts);
    if(group=="close") closeWalks();
    if(group=="lanes") lanes(part,parts);
    if(group=="holds" || group=="ladders") handles(group=="ladders",part,parts);
    if(group=="toys" || group=="gaps") { ty::load(city::section); ridesAndGaps(group=="gaps",part,parts); }
    cp::close();
    if(fclose(report)) { puts("FAIL"); return 2; }
    bool red=failed || (!total && group!="lanes");
    printf("%d attempts %d incomplete\n%s\n",total,failed,red?"FAIL":"PASS");
    return red;
}
