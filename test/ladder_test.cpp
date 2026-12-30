// ladder_test [city.trc]. One trip per flight, including every cell cut.
#include "../src/her_sim.h"
#include <cstdio>
#include <cstdlib>
#include <cassert>
#include <cstring>
#include <string>

namespace trmod { void log(const char*, ...) {} }
namespace trmod::city {
File file;
const void* section(const char* tag,size_t& n) { return file.get<uint8_t>(tag,n); }
}
using namespace trmod;
namespace cl = city::climb;
namespace cp = cityphys;
using P = her::P;
static her::World world;

static P along(P p,P n,float d) { return {p.x+d*n.x,p.y,p.z+d*n.z}; }
static float distance2d(P a,P b) { return std::hypot(a.x-b.x,a.z-b.z); }
static bool joined(P a,P b) { return std::abs(a.y-b.y)<24 && distance2d(a,b)<24; }
static bool stand(P p) { return her::support(p) && her::room(p,762); }

struct Row {
    cl::Hold h;
    int id, next=-1, prev=-1;
};
static std::vector<Row> rows;

static bool start(P& p,P foot,P out,int skip=0) {
    for (float side : {0.f,-88.f,88.f}) for (float d : {308.f,180.f,132.f,248.f,410.f}) {
        P q=along(along(foot,out,d),{out.z,0,-out.x},side);
        auto f=cp::under(q.x,q.y+360,q.z,270,12);
        q.y=f.y;
        if (q.y<her::water-60 && foot.y<=her::water+300 && foot.y>-5000) q.y=her::water;
        else if (std::abs(q.y-foot.y)>970 || !stand(q)) continue;
        if (!her::room(q,762) || skip-- > 0) continue;
        p=q;
        return true;
    }
    return false;
}

static her::Body actor(P p,P face) {
    her::Body b{};
    b.p=p; b.face=face; b.useStride=b.useOver=true;
    b.swim=p.y==her::water && foot::wet(p.x,p.z,p.y);
    return b;
}

static const char* attempt(const Row& first,const Row& last,P& end,int& ticks,int index,bool jump=false) {
    const auto& h=first.h;
    P out{h.nx,0,h.nz}, in{-h.nx,0,-h.nz}, p;
    if (!start(p,h.a,out,index)) return "no floor at foot";
    auto b=actor(p,in);
    her::Keys k;
    k.action=k.slow=k.dash=true;
    k.x=in.x; k.z=in.z;
    bool held=false;
    int still=0;
    const int limit=160+int((last.h.b.y-h.a.y)/7);
    for (int j=0;j<limit;++j) {
        ++ticks;
        k.jump=jump && j==0;
        const float was=b.p.y;
        b.tick(world,k);
        end=b.p;
        if (b.hands.held() && b.hands.grip.h.kind==cl::Ladder) {
            if (!held && b.hands.grip.row!=first.id && !joined(b.hands.grip.h.a,h.b)) return "other ladder";
            held=true;
        }
        if (held && b.hands.stand) {
            if (b.hands.grip.row!=last.id || !stand(end) || distance2d(end,last.h.b)>530 || std::abs(end.y-last.h.b.y)>455) return "wrong landing";
            return "PASS";
        }
        if (held && b.hands.launch) return "lost hold";
        if (held && b.hands.move==cl::Clinging && std::abs(was-end.y)<.1f) ++still;
        else still=0;
        if (still>8 && !b.hands.stepping) return end.y+872>=last.h.b.y ? "no exit" : "obstructed";
        if (held && b.hands.move==cl::Hang) return "broken joint";
        if (!held && j>28) return b.hands.held() ? "other grip" : "no catch";
    }
    return "timeout";
}

static const char* climb(const Row& first,const Row& last,P& end,int& ticks) {
    const char* why="no floor at foot";
    for (int index=0;index<15;++index) {
        const char* result=attempt(first,last,end,ticks,index);
        if (!std::strcmp(result,"no floor at foot")) break;
        if (std::strcmp(result,"no catch") && std::strcmp(result,"other ladder") &&
            std::strcmp(result,"other grip")) return result;
        why=result;
    }
    if (std::strcmp(why,"no floor at foot")) {
        for (int i=0;i<5;++i) {
            const char* result=attempt(first,last,end,ticks,i,true);
            if (!std::strcmp(result,"no floor at foot")) break;
            if (*result=='P') return result;
        }
    }
    return why;
}

static const char* descend(const Row& first,const Row& last,P start,int& ticks) {
    P n{last.h.nx,0,last.h.nz};
    auto b=actor(start,n);
    her::Keys k;
    k.action=k.slow=true; k.up=-1; k.x=n.x; k.z=n.z;
    bool held=false;
    int still=0;
    const int limit=150+int((last.h.b.y-first.h.a.y)/7);
    for (int j=0;j<limit;++j) {
        ++ticks;
        if (!j) k.x=k.z=0;
        else { k.x=n.x; k.z=n.z; }
        k.roll=held && !still && !b.hands.lowering && b.p.y>first.h.a.y+160;
        const float y=b.p.y;
        b.tick(world,k);
        if (held && !b.hands.lowering && b.hands.held() && std::abs(y-b.p.y)<.1f) {
            if (++still>8) return "blocked descent";
        } else still=0;
        if (b.hands.move==cl::Clinging && b.hands.grip.h.kind==cl::Ladder) {
            if (!held && b.hands.grip.row!=last.id) return "other ladder";
            held=true;
        }
        if (held && (!b.hands.held() || b.swim)) {
            if (b.air && b.p.y<=her::water+50 && b.p.y>=her::water-60) {
                for (int fall=0;fall<12 && b.air;++fall) { ++ticks; b.tick(world,{}); }
            }
            if (!b.swim && (b.air || !stand(b.p))) return "fell early";
            return distance2d(b.p,first.h.a)<480 && std::abs(b.p.y-(first.h.a.y<-5000 ? first.h.a.y : (std::max)(first.h.a.y,her::water)))<980 ?
                "PASS" : "stopped high";
        }
        if (!held && j>18) return "missed lip";
    }
    return "timeout";
}

static int survey() {
    cl::Table more;
    size_t n,m;
    auto h=city::section("WGRP",n);
    auto c=city::section("WGCL",m);
    if (h && !more.bind(h,n,c,m)) return 1;
    const auto& base=world.table;
    for (int i=0;i<base.count+more.count;++i) {
        cl::Hold r;
        if ((i<base.count ? base.read(i,r) : more.read(i-base.count,r)) && r.kind==cl::Ladder) rows.push_back({r,i});
    }
    for (int i=0;i<int(rows.size());++i) for (int j=0;j<int(rows.size());++j) {
        if (i==j || !joined(rows[i].h.b,rows[j].h.a) || rows[j].h.b.y<=rows[i].h.b.y) continue;
        rows[i].next=j; rows[j].prev=i;
    }
    int count=0,failed=0,ticks=0;
    cl::enable_body(false); // Skip the visual foot probes in the full-bank check.
    puts("table,row,u,v,foot_m,head_m,up,down,end_y,result");
    for (int i=0;i<int(rows.size());++i) {
        if (rows[i].prev>=0) continue;
        int l=i;
        while (rows[l].next>=0) l=rows[l].next;
        P end;
        auto up=climb(rows[i],rows[l],end,ticks);
        auto down=*up=='P' ? descend(rows[i],rows[l],end,ticks) : "unreached";
        const bool pass=*up=='P' && *down=='P';
        for (int j=i;j>=0;j=rows[j].next) {
            const auto& r=rows[j];
            bool primary=r.id<base.count;
            printf("%s,%d,%.4f,%.4f,%.3f,%.3f,%s,%s,%.3f,%s\n",primary?"HOLD":"WGRP",primary?r.id:r.id-base.count,
                r.h.a.x/1024,r.h.a.z/1024,r.h.a.y/434,r.h.b.y/434,up,down,end.y/434,pass?"PASS":"FAIL");
            ++count;
            if (!pass) ++failed;
        }
    }
    fprintf(stderr,"%d ladder rows, %d failures, %d ticks\n",count,failed,ticks);
    return !count || failed || count!=int(rows.size());
}

int main(int argc,char** argv) {
    const char* path=argc>1 ? argv[1] : std::getenv("TRR_LADDER_CITY");
    if (!path) {
        // Without the data bank, exercise the two ends and an internal joint.
        cl::Hold h[]={{{0,0,0},{0,1200,0},0,-1,cl::Ladder},{{0,1200,0},{0,2200,0},0,-1,cl::Ladder,cl::Top}};
        cl::Space w{{h,nullptr,2},nullptr,[](P p,float){return p.y>=0 && (p.z<-94 || p.y>=2200);},
            [](P p){return std::abs(p.y-(p.z<0?0:2200))<12;}};
        cl::Tick t;
        t.p={0,0,-135}; t.face={0,0,1}; t.towards=t.key.modern=true; t.key.up=1;
        cl::Motion a;
        for (int j=0;j<250 && !a.stand;++j) { t.done=a.move==cl::Pull; a.step(w,t); t.p=a.p; }
        assert(a.stand && a.p.y==2200 && a.p.z>0);
        t.key.action=true; t.key.up=-1; t.face={0,0,-1};
        a.step(w,t); assert(a.lowering);
        for (int j=0;j<250 && a.held();++j) { t.p=a.p; a.step(w,t); }
        assert(a.stand && a.p.y<12 && a.p.z<0);
        return 0;
    }
    std::string why, name=path;
    if (!city::file.load(std::wstring(name.begin(),name.end()).c_str(),why) || !cp::load(city::section,why)) {
        puts(why.c_str()); return 1;
    }
    world.bind(city::section,&city::file);
    int result=survey();
    cp::close();
    return result;
}
