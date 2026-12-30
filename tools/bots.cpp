// bots city.trc [starts per player] [seed] [prefix]
// Build with city_physics.cpp and city_climb.cpp /DCITY_CLIMB_TEST.
// Add /DHER_STRIDE and /DHER_OVER to compare their pure cores in one pass.
// Writes in the working directory. No game, renderer or saves.
#include <chrono>
#include <random>
#include <set>
#include <array>
#include <cstdlib>
#include "her_sim.h"
using namespace trmod;
namespace trmod { void log(const char*, ...) {} }
namespace trmod::city { File file; const void* section(const char* tag,size_t& n) { return file.get<uint8_t>(tag,n); } }
her::World world;
bool openCity(std::string name) {
    std::string why;
    if (!city::file.load(std::wstring(name.begin(),name.end()).c_str(),why) || !cityphys::load(city::section,why)) { puts(why.c_str()); return false; }
    world.bind(city::section,&city::file);
    return true;
}

namespace {
namespace cp=cityphys;
using her::P;
using std::string;
enum Who { Runner, Climber, Child, Short, Show, Swim, Stubborn, Clumsy, Night, Stroll, Count };
const char* people[]={"runner","climber","child","short-cutter","show-off","swimmer","stubborn","clumsy","night walker","stroller"};
enum Aim { Pass, On, Through, Up, Land, Water, Out, Door, Along, Under };
struct Goal {
    Aim aim;
    P start, object, end;
    string name, wish;
    int row=-1;
    float radius=165, flank=0;
};
struct BodyRow {
    uint8_t kind,matter,flags,parts;
    uint32_t first;
    float mass,friction,bounce,snap,half[3],mid[3];
};
struct Wall { float x,z,x1,z1,half,low,high; unsigned matter; };
const city::Thing* props;
const BodyRow* body;
size_t count;
std::vector<string> names;
std::vector<Goal> choices[Count];
std::mt19937 rng;
unsigned pick(unsigned n) { return rng()%n; }
float length(P a,P b) { return std::hypot(a.x-b.x,a.z-b.z); }
P shift(P p,P n,float d) { return {p.x+n.x*d,p.y,p.z+n.z*d}; }
P side(P n) { return {n.z,0,-n.x}; }
P way(P a,P b) {
    float d=std::max(.001f,length(a,b));
    return {(b.x-a.x)/d,0,(b.z-a.z)/d};
}
P high(P p,float y) { p.y+=y; return p; }
bool has(const string& s,std::initializer_list<const char*> words) {
    for (auto w:words) if (s.find(w)!=string::npos) return true;
    return false;
}
const string& nameOf(int i) { return names[props[i].mesh-city::file.first_prop]; }
string plain(string s) {
    if (s=="city" || s=="estate" || s=="people" || s=="executive" || s=="hatch80" || s=="hatch90") return "car";
    if (has(s,{"roof2_stack"})) return "chimney";
    if (has(s,{"yard97_","obj2_","nod_","greens_","big2_","high_","prom_","shore_","roof2_"})) s.erase(0,s.find('_')+1);
    if (s.find('.')!=string::npos) s.resize(s.find('.'));
    while (!s.empty() && (s.back()=='_' || (s.back()>='0' && s.back()<='9'))) s.pop_back();
    std::replace(s.begin(),s.end(),'_',' ');
    return s;
}
bool stand(P& p,bool ground=true) {
    if (p.x<150 || p.z<150 || p.x>524100 || p.z>524100) return false;
    if (ground) p.y=cp::ground(p.x,p.y+762,p.z);
    auto f=cp::under(p.x,p.y,p.z,110,32);
    if (f.y<her::water-60 || std::fabs(f.y-p.y)>170) return false;
    p.y=f.y;
    return cp::space(p.x,p.y+3,p.z,760,110);
}
bool visible(const Goal& g) {
    auto a=high(g.start,665),b=high(g.object,70);
    float from[]={a.x,a.y,a.z},to[]={b.x,b.y,b.z};
    auto h=cp::ray(from,to,cp::SEE_FIXED);
    return !h.hit || (h.kind==cp::PROP && g.row==h.index) || (1-h.t)*length(a,b)<190;
}
void offer(Who who,Goal g) { choices[who].push_back(std::move(g)); }

void streets() {
    size_t n,nb;
    auto& f=city::file;
    auto text=f.get<char>("PNAM",n);
    for (size_t i=0;i<n;) {
        const size_t len=strnlen(text+i,n-i);
        names.emplace_back(text+i,len); i+=len+1;
    }
    body=f.get<BodyRow>("BODY",nb);
    props=f.get<city::Thing>("THNG",count);
    for (int i=0;i<int(count);i++) {
        const auto& t=props[i];
        unsigned id=t.mesh-f.first_prop;
        if (id>=nb || id>=names.size()) continue;
        const string& name=names[id];
        const auto& b=body[id];
        const bool gate=has(name,{"gate_open","_ajar","yard_gate"});
        if (!gate && !b.kind) continue;
        const float a=-float(t.yaw)*6.2831853f/65536, s=t.scale/4096.f;
        P nrm{std::sin(a),0,std::cos(a)},across=side(nrm);
        float depth=b.half[2]*s,wide=b.half[0]*s;
        P p=shift(shift({t.p[0],t.p[1],t.p[2]},across,s*b.mid[0]),nrm,-s*b.mid[2]);
        if (pick(2)) nrm=shift({},nrm,-1);
        if (gate) {
            offer(Short,{Through,shift(p,nrm,-970),high(p,340),shift(p,nrm,760),name,"through that gate into the yard",i});
            continue;
        }
        if (depth>wide) { std::swap(depth,wide); std::swap(nrm,across); }
        const float h=(b.mid[1]+b.half[1])*s;
        if (h<80 || h>3400 || depth>1200 || wide>3300) continue;
        P top=high(p,h),from=shift(p,nrm,-depth-1120),past=shift(p,nrm,depth+710);
        string what=plain(name);
        if (has(name,{"wall","hedge","fence","gate_","railing","barrier","chain"}) && h<1250) {
            offer(Short,{Through,from,top,past,name,"over that "+what+" to the other side",i});
        }
        if (wide>200 && h<1600 && depth>74) {
            P end=shift(top,nrm,-std::max(0.f,depth-245));
            if (has(name,{"bench","_seat","settle"})) {
                // The slats will do. Requiring a landing on the backrest
                // marks a perfectly good seat as a miss.
                auto u=cp::under(end.x,top.y,end.z,8,18);
                if (u.y>p.y+110 && u.y<top.y && (u.kind!=cp::PROP || u.index==i)) end.y=u.y;
            }
            Goal g{On,from,top,end,name,"get onto that "+what,i,std::min(260.f,depth+55)};
            offer(Climber,g); offer(Clumsy,g);
            if (has(name,{"shelter","shed","bench","seat","skylight","skip","crate","swing","pallet","hut","bin","slide","stack","net","tank","tractor","lorry","van"})) offer(Child,g);
            if (h<900) { g.aim=Land; g.wish="jump onto that "+what; g.start=shift(from,nrm,-1430); offer(Show,g); }
        }
        if (has(name,{"shelter","stall","parasol","swing","scaffold","goal_post","bandstand","porch","awning","gantry"}))
            offer(Child,{Under,from,high(p,590),p,name,"under that "+what,i});
        if (has(name,{"nod_","fountain","kiosk","trolley","pram","piano","barrow","scooter","crane","statue","tent","cone","skip","anchor","drum","trailer"}))
            offer(Child,{Pass,from,high(p,300),past,name,"get behind that "+what,i,165,wide+220});
        if (depth<=500 && wide<=560 && h>150) {
            float off=wide+float(pick(150));
            P line=shift(p,across,off);
            offer(Runner,{Pass,shift(line,nrm,-1800),high(p,350),shift(line,nrm,4500),name,"cut close past that "+what+" at speed",i,315});
            if (wide>=110) offer(Stubborn,{Through,from,high(p,std::min(h,650.f)),past,name,"find a way past that "+what,i});
        }
        if (wide>=515 && h>=160) {
            P middle=shift(p,nrm,-depth-147);
            offer(Stroll,{Along,shift(middle,across,-wide),high(p,300),shift(middle,across,wide),name,"walk beside that "+what+" and look",i,130});
        }
    }
    const auto* walls=f.get<Wall>("WALL",n);
    for (size_t i=0;i<n;i++) {
        const auto& wall=walls[i];
        P a{wall.x,wall.low,wall.z},b{wall.x1,wall.low,wall.z1},dir=way(a,b),normal=side(dir);
        if (length(a,b)<900) continue;
        P p=shift(a,dir,length(a,b)*.5f);
        p.y=wall.high;
        if (pick(2)) normal=shift({},normal,-1);
        float d=std::min(1950.f,length(a,b)*.45f);
        P q=shift(p,normal,wall.half+146);
        offer(Stroll,{Along,shift(q,dir,-d),p,shift(q,dir,d),"wall","walk along that wall",-1,130});
        if (wall.high-wall.low<1350) offer(Short,{Through,shift(p,normal,-1150),p,shift(p,normal,780),"wall","over that wall"});
        P line=shift(a,dir,-wall.half-60);
        offer(Runner,{Pass,shift(line,normal,-1650),a,shift(line,normal,4050),"wall end","cut the corner by that wall",-1,315});
    }
}
void roofs() {
    for (int i=0;i<world.table.count;i++) {
        city::climb::Hold h;
        if (!world.table.read(i,h)) continue;
        P n{h.nx,0,h.nz},p{(h.a.x+h.b.x)/2,h.a.y,(h.a.z+h.b.z)/2};
        if (h.kind==city::climb::Pipe || h.kind==city::climb::Ladder) {
            p=h.a;
            if (length({},n)<.7f) continue;
            bool pipe=h.kind==city::climb::Pipe;
            offer(Climber,{Up,shift(p,n,950),high(p,620),high(p,std::min(1480.f,h.b.y-h.a.y-125)),pipe?"pipe":"ladder",pipe?"climb that pipe":"go up that ladder"});
        }
        if (h.kind!=city::climb::Ledge || !(h.flags&city::climb::Top) || length(h.a,h.b)<480) continue;
        P back=shift(p,n,-205);
        offer(Climber,{On,shift(p,n,1000),p,back,"ledge","catch that edge and pull up",-1,245});
        P take=shift(p,n,-650),out=shift(p,n,1950);
        offer(Show,{Land,take,p,out,"roof edge","leap off that edge to the next landing",-1,440});
    }
}
void night() {
    size_t nf,ng;
    auto fronts=city::file.get<city::Facade>("FACD",nf);
    auto grid=city::file.get<uint16_t>("GRID",ng);
    for (size_t i=0;i<nf;i++) {
        auto& f=fronts[i]; P along{f.along[0],0,f.along[1]},n=side(along);
        for (unsigned j=0;j<f.cols;j++) {
            if (f.grid+j>=ng) continue;
            int m=grid[f.grid+j];
            bool shop=m==39 || m==42, shutter=m==26 || m==44;
            if (!shop && !shutter && m!=13 && m!=4 && m!=43 && m!=47) continue;
            P p=shift({f.o[0],f.o[1],f.o[2]},along,(j+(shop?.86f:.5f))*f.cell[0]);
            offer(Night,{Door,shift(p,n,1940),high(p,460),shift(p,n,245),shop?"shop":shutter?"shutter":"door",
                shop?"try that shop after closing":shutter?"try the shutter at night":"reach the knocker at night",-1,218});
        }
    }
}
void coast() {
    // Bracket the waterline in both directions, including the far bank.
    for (int j=1;j<512;j++) for (int i=1;i<512;i++) {
        P a{i*1024.f,her::water,j*1024.f};
        bool wet=foot::wet(a.x,a.z,a.y);
        for (P dir:{P{1,0,0},P{0,0,1}}) {
            P b=shift(a,dir,1024);
            if (wet==foot::wet(b.x,b.z,b.y)) continue;
            P sea=wet?a:b,land=wet?b:a,n=way(sea,land);
            for (int k=0;k<6;k++) {
                P p=shift(sea,n,length(sea,land)*.5f);
                if (foot::wet(p.x,p.z,p.y)) sea=p; else land=p;
            }
            P from=shift(sea,n,-1170),to=shift(land,n,535);
            if (!foot::wet(from.x,from.z,her::water)) continue;
            to.y=cp::ground(to.x,her::water+762,to.z);
            if (to.y<her::water-60 || to.y>her::water+2200) continue;
            const char* name=to.y>her::water+500?"quay":"bank";
            offer(Swim,{Out,from,land,to,name,string("swim ashore at that ")+name});
            offer(Swim,{Water,to,sea,from,name,string("get in off that ")+name+" and swim out"});
        }
    }
}

bool prepare(Goal& g) {
    if (g.aim==Out) {
        if (!cp::space(g.start.x,her::water-130,g.start.z,260,110)) return false;
    } else if (!stand(g.start,g.name!="roof edge")) return false;
    if (g.aim==Land && g.name=="roof edge") {
        g.end.y=foot::below(g.end.x,g.start.y,g.end.z);
        if (g.start.y-g.end.y<240 || g.start.y-g.end.y>3950 || !stand(g.end,false)) return false;
    } else if (g.aim!=On && g.aim!=Up && g.aim!=Water && g.aim!=Door && g.aim!=Under) {
        if (!stand(g.end) || (g.aim!=Out && std::fabs(g.end.y-g.start.y)>680)) return false;
    }
    if (g.aim==Under) g.end.y=cp::ground(g.end.x,g.start.y+762,g.end.z);
    if (g.aim==Up && g.end.y<g.start.y+450) return false;
    if ((g.aim==On || g.aim==Land) && g.name!="roof edge" &&
        (g.end.y-g.start.y<120 || g.end.y-g.start.y>3500)) return false;
    if (g.aim==Door && std::fabs(g.end.y-g.start.y)>365) return false;
    if (g.aim==Through && g.wish.find("over")==0 && g.object.y-g.start.y>1500) return false;
    if (g.aim!=Out && g.aim!=Water && std::fabs(g.object.y-g.start.y)>3700) return false;
    return length(g.start,g.end)>560 && visible(g);
}

struct Frame {
    P p;
    float speed,fall,left;
    int keys,move,kind,row;
};
struct Result {
    string cause,block;
    P at,from;
    int ticks=0,snag=0,turns=0,attempt=0;
    bool did=false;
};
const char* label(cp::Stand s) {
    if (s.kind==cp::PROP && unsigned(s.index)<count) return nameOf(s.index).c_str();
    return s.kind==cp::BUILDING?"building":s.kind==cp::WALL?"wall":s.kind==cp::GROUND?"ground":"";
}
long long steps=0;
Result tryWay(const Goal& g,Who who,int attempt,int mode,Frame* trace) {
    her::Body b;
#if defined(HER_STRIDE)
    b.useStride=(mode&1)!=0;
#endif
#if defined(HER_OVER)
    b.useOver=(mode&2)!=0;
#endif
    b.p=g.start;
    b.swim=g.aim==Out;
    P line=way(g.start,g.end),right=side(line);
    float sign=attempt%2?1.f:-1.f;
    if (who==Stubborn && attempt) {
        // Approach the same centre from either side, up to 50 degrees off.
        float a=sign*((attempt+1)/2)*.174533f;
        P q=shift(shift(g.object,line,-length(g.start,g.object)*std::cos(a)),right,length(g.start,g.object)*std::sin(a));
        if (stand(q) && std::fabs(q.y-g.start.y)<220) b.p=q;
        else line=way(b.p,shift(g.object,right,430*sign));
    }
    Result r; r.at=r.from=b.p; r.attempt=attempt;
    int stalled=0,still=0,planted=0;
    bool rose=false,dropped=false,launched=false,stuck=false,slipped=false;
    P prev{},start=b.p;
    float best=length(b.p,g.end);
    cp::Stand block;
    for (int t=0;t<360;t++) {
        const float dist=length(b.p,g.end),toThing=length(b.p,g.object);
        const float before=(g.object.x-b.p.x)*line.x+(g.object.z-b.p.z)*line.z;
        P target=g.end;
        if (who==Stubborn && before>230) target=g.object;
        if (who==Stubborn && length(start,g.start)<1 && attempt && before>230)
            target=shift(g.object,right,sign*(attempt+1)*67.f);
        if (who==Child && g.aim==Pass && before>-length(g.object,g.end)+520) {
            float clearance=std::max(g.flank,attempt==2?1020.f:610.f);
            float d=std::clamp(before-220.f,-length(g.object,g.end)+420.f,length(g.object,start)-380.f);
            target=shift(shift(g.object,right,sign*clearance),line,-d);
        }
        if (who==Night && attempt && dist>590) target=shift(shift(g.end,line,-385),right,sign*480);
        if ((who==Runner || who==Stroll || who==Short) && attempt && before>0)
            target=shift(shift(g.start,line,length(g.start,g.object)),right,sign*(who==Runner?320.f:146.f));
        P dir=way(b.p,target);
        if (who==Clumsy && t<14) dir=way(b.p,shift(target,right,sign*(attempt==2?570.f:365.f)));
        her::Keys k;
        k.x=dir.x; k.z=dir.z;
        k.slow=who==Stroll || who==Night;
        k.dash=who==Runner || (who==Show && attempt==1) || (who==Clumsy && attempt==2);
        bool reach=g.aim==On || g.aim==Up || g.aim==Through || g.aim==Out;
        k.action=(reach && (who==Climber || attempt>0 || who==Swim)) || b.hands.held();
        if (who==Stubborn) k.action=attempt>=5 || b.hands.held();
        if (who==Clumsy) k.action=toThing<340 || b.air || b.hands.held();
        if (b.hands.move==city::climb::Hang && b.hands.age>38) k.side=int(sign);
        const float take=g.aim==Land?(attempt==0?1550.f:attempt==1?2310.f:1170.f):
            who==Clumsy?float(225+attempt*190):attempt==1?810.f:530.f;
        bool jump=g.aim==Land || who==Clumsy || (reach && attempt>=1 && who!=Swim && (who!=Stubborn || attempt>=7));
        if (g.aim==Through && g.wish.find("through")==0 && attempt<2) jump=false;
        bool edge=g.aim==Land && g.name=="roof edge";
        bool ready=edge ? before<=(attempt==0?190.f:attempt==1?390.f:510.f) : dist<=take || stalled>3;
        if (jump && !b.air && !launched && !b.hands.held() && t>=3 && ready) { k.jump=true; launched=true; }
        if (b.hands.move==city::climb::Wall && b.hands.age%80==48 && attempt) k.jump=true;
        if (who==Swim && attempt && before>80 && t<20) {
            k.x+=right.x*sign*.48f; k.z+=right.z*sign*.48f;
        }
        P old=b.p;
        b.tick(world,k); ++steps;
        int move=b.hands.move;
#if defined(HER_OVER)
        if (b.over.busy()) move=10+int(b.over.plan.move);
#endif
        float left=length(b.p,g.end),progress=dist-left;
        if (trace) trace[t]={b.p,b.speed,b.fall,left,k.jump+2*k.action+4*k.dash+8*k.slow,move,b.hit.kind,b.hit.index};
        r.ticks=t+1;
        if (edge && !launched && b.air) { dropped=true; break; }
        if (b.hit.kind!=cp::NOTHING || b.hit.stuck) { block=b.hit; r.at=old; }
        stuck|=b.hit.stuck;
        float gone=length(b.p,old);
        P d{b.p.x-old.x,b.p.y-old.y,b.p.z-old.z};
        if (!move && !b.air && d.x*prev.x+d.z*prev.z<-16 && gone<38) ++r.turns;
        prev=d;
        stalled=(!move && !b.air && !b.gait.rest && gone<9 && std::fabs(d.y)<9)?stalled+1:0;
        r.snag=std::max(r.snag,stalled);
        if (left<best-9 || std::fabs(d.y)>3 || move==city::climb::Pull || move==city::climb::Vault) { best=left; still=0; }
        else ++still;
        rose|=(b.air && b.fall<0) || (move!=0 && move!=17);
        dropped|=b.harm || (b.landed && start.y-b.p.y>1400 && g.aim!=Land);
        slipped|=b.hands.slid;
        bool ok=!move && !b.air && left<=g.radius;
        if (g.aim==Water) ok=ok && b.swim;
        else if (g.aim==Up) ok=b.p.y>=g.end.y && left<=380;
        else if (g.aim==Door) ok=ok && std::fabs(b.p.y-g.end.y)<355;
        else if (g.aim==Land || g.aim==On) {
            ok=ok && !b.swim && std::fabs(b.p.y-g.end.y)<=125 &&
                (g.aim!=Land || (rose && launched && (b.landed || planted>0)));
            if (ok && g.row>=0 && !b.car) {
                auto u=cp::under(b.p.x,b.p.y,b.p.z,40,30);
                // STEP or a roof can replace the BODY of a fitted prop.
                ok=(u.kind==cp::PROP && u.index==g.row) ||
                    (u.kind!=cp::PROP && std::fabs(u.y-g.end.y)<24 && std::fabs(b.p.y-u.y)<12);
            }
        } else ok=ok && !b.swim && std::fabs(b.p.y-g.end.y)<275;
        planted=ok?planted+1:0;
        if (planted>=(g.aim==Land || g.aim==On?2:1)) { r.did=true; break; }
        if (g.aim==Land && b.landed && !ok) break;
        if (stalled>=18 || still>=54 || b.harm || (b.swim && who!=Swim) ||
            (b.landed && g.aim==Land && progress<0 && left>g.radius)) break;
    }
    r.block=label(block);
    if (r.did) r.cause=r.snag>=4?"snag":"did";
    else if (stuck) r.cause="stuck";
    else if (r.turns>=4) r.cause="trembling";
    else if (slipped) r.cause="slid off";
    else if (dropped || (b.swim && g.aim!=Out) || (rose && g.aim==Land && b.p.y<start.y-480 && b.p.y<g.end.y-125)) r.cause="fell";
    else if (!r.block.empty() && stalled>=4) r.cause="stopped";
    else if (b.hands.held()) r.cause="still climbing";
    else if (rose && (g.aim==Land || g.aim==On)) r.cause="missed landing";
    else r.cause="took too long";
    if (r.block.empty()) r.at=b.p;
    return r;
}

struct Report {
    FILE* wishes;
    FILE* traces;
    FILE* attempts;
    int total[4]={},clean[4]={};
    int examples[Count][2]={};
    bool open(const string& prefix) {
        wishes=fopen((prefix+"WISHES.csv").c_str(),"wb");
        traces=fopen((prefix+"ticks.csv").c_str(),"wb");
        attempts=fopen((prefix+"tries.csv").c_str(),"wb");
        if (!wishes || !traces || !attempts) return false;
        fprintf(wishes,"who,u,v,height,thing,wish,result,cause,by,snag,ticks,attempt,id,start_u,start_v,start_y,end_u,end_v,end_y,contact_u,contact_v,contact_y,base,stride,over,both,row\n");
        fprintf(traces,"id,attempt,tick,x,y,z,speed,fall,left,keys,move,kind,row\n");
        fprintf(attempts,"id,mode,attempt,cause,block,snag,ticks,u,v,y\n");
        return true;
    }
    void survey(const Goal& g,Who who,int id,int mask) {
        Result results[4];
        Frame trace[360],saved[360];
        for (int m=0;m<=mask;++m) {
            if (m&~mask) continue;
            auto& best=results[m];
            int tries=who==Stubborn?10:3;
            for (int a=0;a<tries;a++) {
                auto r=tryWay(g,who,a,m,m==mask?trace:nullptr);
                fprintf(attempts,"%d,%d,%d,%s,%s,%d,%d,%.3f,%.3f,%.0f\n",id,m,a,r.cause.c_str(),r.block.c_str(),r.snag,r.ticks,r.at.x/1024,r.at.z/1024,r.at.y);
                if (!a || (r.did && (!best.did || r.snag<best.snag || (r.snag==best.snag && r.ticks<best.ticks)))) {
                    best=r;
                    if (m==mask) std::copy_n(trace,r.ticks,saved);
                }
            }
            total[m]+=best.did;
            clean[m]+=best.cause=="did";
        }
        auto& r=results[mask];
        if (examples[who][r.did]++<2) {
            for (int i=0;i<r.ticks;i++) {
                auto& x=saved[i];
                fprintf(traces,"%d,%d,%d,%.2f,%.2f,%.2f,%.2f,%.2f,%.2f,%d,%d,%d,%d\n",id,r.attempt,i+1,x.p.x,x.p.y,x.p.z,x.speed,x.fall,x.left,x.keys,x.move,x.kind,x.row);
            }
        }
        string outcome=r.cause;
        if (r.cause=="snag") outcome="snag of "+std::to_string(r.snag)+" ticks then did";
        if (r.cause=="stopped") outcome+=" by "+r.block;
        if (g.aim==Door && r.did) {
            constexpr int hour=23;
            bool shut=(g.name=="shop" && (hour<8 || hour>=18)) || (g.name=="shutter" && (hour<7 || hour>=17));
            outcome=shut?"did reach closed frontage":"did reach door";
        }
        fprintf(wishes,"%s,%.3f,%.3f,%.0f,%s,%s,%s,%s,%s,%d,%d,%d,%d,%.3f,%.3f,%.0f,%.3f,%.3f,%.0f,%.3f,%.3f,%.0f",
            people[who],g.object.x/1024,g.object.z/1024,g.object.y,g.name.c_str(),g.wish.c_str(),outcome.c_str(),r.cause.c_str(),r.block.c_str(),
            r.snag,r.ticks,r.attempt,id,r.from.x/1024,r.from.z/1024,r.from.y,g.end.x/1024,g.end.z/1024,g.end.y,r.at.x/1024,r.at.z/1024,r.at.y);
        for (auto& v:results) fprintf(wishes,",%s",v.cause.c_str());
        fprintf(wishes,",%d\n",g.row);
    }
};
}
int main(int argc,char** argv) {
    if (argc<2) { puts("bots city.trc [starts per player] [seed] [prefix]"); return 1; }
    auto begin=std::chrono::steady_clock::now();
    const auto seconds=[&] { return std::chrono::duration<double>(std::chrono::steady_clock::now()-begin).count(); };
    const int starts=argc>=3?std::atoi(argv[2]):200;
    rng.seed(argc>=4?unsigned(std::atoi(argv[3])):1997u);
    if (!openCity(argv[1])) return 2;
    streets(); roofs(); night(); coast();
    Report report;
    if (!report.open(argc>=5?argv[4]:"")) { cp::close(); return 3; }
    int mask=0;
#if defined(HER_STRIDE)
    mask|=1;
#endif
#if defined(HER_OVER)
    mask|=2;
#endif
    int id=0;
    for (int i=0;i<Count;i++) {
        auto& pool=choices[i];
        std::shuffle(pool.begin(),pool.end(),rng);
        std::set<std::pair<int,int>> sites;
        int got=0,old=report.total[mask];
        // Give different streets a turn before repeating a neighbourhood.
        for (int grid:{12288,4096,512,1}) {
            for (auto& g:pool) {
                if (got>=starts) break;
                if (g.name.empty()) continue;
                auto cell=std::make_pair(int(g.start.x)/grid,int(g.start.z)/grid);
                if (sites.count(cell) || !prepare(g)) continue;
                sites.insert(cell);
                report.survey(g,Who(i),++id,mask);
                g.name.clear(); ++got;
                if (seconds()>86) { puts("Time limit reached. Partial survey."); cp::close(); return 4; }
            }
            sites.clear();
        }
        printf("%s %d/%d did (%d candidates) %.2fs\n",people[i],report.total[mask]-old,got,int(pool.size()),seconds());
        fflush(stdout);
    }
    fclose(report.wishes); fclose(report.traces); fclose(report.attempts);
    cp::close();
    for (int i=0;i<4;i++) if (!(i&~mask)) printf("mode %d: %d/%d reached, %d clean\n",i,report.total[i],id,report.clean[i]);
    printf("%lld ticks %.2f hours simulated in %.2fs\n",steps,steps/108000.,seconds());
    return id==starts*Count?0:5;
}
