#include "tide_bay.h" // JOY tide
#include "city_beach.h"
#include "city_gl.h"
#include <atomic>
#include <algorithm>
#include <cmath>
#include <mutex>

namespace trmod::beach {
namespace {
constexpr float pi = 3.14159265f;
constexpr float post[] = {12,21,32.5f,39,50.5f,64,76};
constexpr int bays[] = {20,22,23,20,22,21,20};
constexpr float steps[] = {44,26,58};
// Beyond the bottom riser in front4, before turning across the sand.
constexpr float landing[] = {6.58f,7.38f,5.56f};
float dot(UV a, UV b) { return a.u*b.u+a.v*b.v; }
float slope(float v) { return (wall(v+2)-wall(v-2))*.25f; }
UV normal(float v) {
    float m = slope(v);
    return UV{1,-m}*(1/std::sqrt(1+m*m));
}
uint32_t hash(uint32_t a) {
    a ^= a>>16; a *= 0x7feb352du; a ^= a>>15; a *= 0x846ca68bu;
    return a^(a>>16);
}
float rnd(uint32_t a) { return float(hash(a)&65535)/65536; }
const char* const reasons[][4] = {
    {"We're digging a channel to the sea.", "We've come down for the paddling.", "The little one's after a crab.", "We're here till the tide comes in."},
    {"We're having a swim between the flags.", "We've got the afternoon off.", "We brought a ball down.", "We're waiting for the others."},
    {"It's out of the wind down here.", "We've hired the chairs till five.", "We come down for the sea air.", "We're having our tea by the wall."}
};
std::mutex gate;
Lara here = {-1e6f,0,0,0};
Report last;
}
float distance(UV a, UV b) { return std::sqrt(dot(a-b,a-b)); }
float wall(float v) {
    constexpr UV w[] = {{330,5.8f},{330.4f,19.8f},{331.1f,32.8f},{332.4f,45.7f},
                        {334,57.6f},{335.7f,69.5f},{338.2f,84.3f},{340.7f,98.1f}};
    for (int i=1;i<8;++i) if (v<=w[i].v)
        return w[i-1].u+(v-w[i-1].v)*(w[i].u-w[i-1].u)/(w[i].v-w[i-1].v);
    return 340.7f;
}
UV groyne(int i, float along) {
    return UV{wall(post[i]),post[i]}+normal(post[i])*(1.8f*float(bays[i])*K*along);
}
float clearance(UV p) {
    float r = 100;
    for (int i=0;i<7;++i) {
        UV a=groyne(i,0), d=groyne(i,1)-a;
        r=std::min(r,distance(p,a+d*std::clamp(dot(p-a,d)/dot(d,d),0.f,1.f)));
    }
    return r;
}
float tide(float) { return trmod::tide::now(); } // JOY tide
namespace { std::atomic<Local> local{nullptr}; }
void water_from(Local f) { local=f; }
float water_at(float x,float z) {
    // The moving water where it is worked out, else the level tide.
    const Local f=local.load(std::memory_order_acquire);
    float y;
    return f && f(x,z,y) ? y : trmod::tide::sea(x,z);
}
int capacity(Day d) {
    if (d.rain>.09f || d.wind>.74f || d.date<88 || d.date>278) return 0;
    int peak=d.date>=212 && d.date<243 ? 220 : d.date>=181 && d.date<255 ? 172 :
             d.date>=151 && d.date<267 ? 104 : d.date>=120 && d.date<151 ? 60 : 16;
    float heat=std::clamp(.58f+.044f*(d.warmth-10),.18f,1.f);
    if (peak==60 && d.warmth>=16) heat=1;
    if (!d.holiday) heat*=peak>=172 ? .84f : .68f;
    if (d.wind>.54f) heat*=.56f;
    if (d.rain>.025f) heat*=.36f;
    return int(float(peak)*heat+.5f);
}
void Path::add(UV p) {
    if (n) length+=distance(points[n-1],p)/K;
    points[n]=p; at[n++]=length;
}
// The bend after the last post stays in place. Remeasure the walk
// after that bend, including the extra time to get back to the rug.
void Path::end(UV target) {
    if (n<2) return;
    --n; length=at[n-1]; add(target);
}
UV Path::walk(float m, float& yaw) const {
    int i=1;
    while (i<n-1 && at[i]<m) ++i;
    UV d=points[i]-points[i-1];
    yaw=std::atan2(d.u,d.v);
    return points[i-1]+d*std::clamp((m-at[i-1])/std::max(.001f,at[i]-at[i-1]),0.f,1.f);
}
void Plan::make(int date,Stops stops) {
    n=people=0;
    // The three stairs have a clear landing and a lane to the water. Two pitches
    // share a narrow passage. Walking the passages backwards also gets one home.
    struct Site { int stair; float depth, side, aisle, score; };
    Site sites[108];
    int count=0;
    for (int row=0;row<6;++row) for (int col=0;col<6;++col) for (int j=0;j<3;++j) {
        uint32_t k=hash(uint32_t(date*109+row*18+col*3+j));
        constexpr float depth[][6]={{1.44f,3.44f,5.44f,7.79f,9.97f,12.06f},
                                   {1.55f,3.59f,5.7f,8.75f,10.8f,12.85f},
                                   {1.63f,3.67f,6.68f,8.69f,10.7f,12.71f}};
        float v=steps[j], x=depth[j][col]+.16f*(rnd(k)-.5f);
        float sign=row%2 ? 1.f : -1.f, z=sign*(1.91f+2.04f*float(row/2)+.14f*(rnd(k+2)-.5f));
        if ((row==4 && j!=2) || (j==1 && row==0 && col>=2)) continue;
        UV a{wall(v),v}, f=normal(v), r{-f.v,f.u}, p=a+f*x+r*z;
        if (clearance(p)<1.22f || distance(p,{342,26})<3.f || distance(p,{334.1f,46.8f})<1.76f ||
            distance(p,{339,54})<1.95f || distance(p,{334,22.9f})<1.65f ||
            (p.u>340 && p.u<346 && std::abs(p.v-60)<1.5f)) continue;
        float aisle=sign*(row<2 ? .87f : row<4 ? 2.93f : 4.97f);
        sites[count++]={j,x,z,aisle,rnd(k+3)+.18f*float(j)+.044f*std::abs(z)};
    }
    std::sort(sites,sites+count,[](const Site& a,const Site& b){return a.score<b.score;});
    for (int i=0;i<count && n<72;++i) {
        Site q=sites[i];
        // The permanent hollow north of the v50.5 groyne floods well
        // behind the waterline. Leave both low pitches to the tide.
        if(q.stair==2 && q.side<-5 && (q.depth>10 || q.depth<2)) continue;
        // Keep clear of the wreck pool on the far side of the lookout.
        if(q.stair==1 && q.side>3 && q.depth>12) continue;
        uint32_t k=hash(uint32_t(1727*date+71*i+5));
        float v=steps[q.stair];
        UV a{wall(v),v}, f=normal(v), r{-f.v,f.u};
        const auto at=[&](float x,float z){return a+f*x+r*z;};
        Group g={};
        g.seed=k; g.depth=q.depth; g.side=q.side; g.stair=q.stair; g.pitch=at(q.depth,q.side);
        g.angle=1.67f+.65f*(rnd(k+1)-.5f);
        g.party=q.depth<2.8f ? Pensioners : q.depth>8 && k%3!=0 ? Friends : Family;
        g.count=g.party==Family ? 4 : g.party==Friends ? 3 : 2;
        g.first=people; g.from=From(k%4);
        g.purpose=reasons[g.party][(k>>6)%4];
        g.pace=g.party==Pensioners ? 1.02f : 1.24f+.23f*rnd(k+7);
        g.arrive=8.83f+1.66f*rnd(k+6)+(i%6==4 ? 2.13f : 0);
        g.pack=16.64f+.93f*rnd(k+8);
        const float cross=q.stair==1 ? 23.f : 44.f;
        Path& w=g.way;
        if (g.from==Hotel) {
            w.add({335,101}); w.add({330,76}); w.add({330.6f,58});
            if (v<58) w.add({330.6f,44});
            if (v==26) w.add({329.6f,v});
        }
        else {
            if (g.from==Coach) {
                // The bus drops them on the coast road beside the shelter.
                w.add({325.25f,53.81f});
                w.add({325.24f,44.02f});
                if(q.stair==1) w.add({329.53f,41.3f});
            }
            if (g.from==Car) w.add({307,cross-2.6f});
            if (g.from==Town) w.add({303,cross});
            if (g.from!=Coach) {
                // Two halves of the pelican meet on the central island.
                w.add({315.2f,cross==44 ? 45.49f : cross});
                if(cross==44) {w.add({319.5f,45.49f});w.add({319.83f,44.02f});}
                w.add({324,cross});
            }
        }
        if (g.from!=Hotel) {
            if(q.stair==1 && g.from==Coach) w.add({329.35f,26});
            else w.add({326,v});
        }
        w.add(at(-1,0)); w.add(a);
        float end=landing[q.stair];
        w.add(at(end,0));
        const auto pitch=[&](Path& p){p.add(at(end,q.aisle));p.add(at(q.depth,q.aisle));p.add(g.pitch);};
        pitch(w);
        for (Path* e:{&g.ice,&g.loo}) {
            for (int j=w.n-1;j>=w.n-6;--j) e->add(w.points[j]);
            // Pass seaward of the floral clock. The lavatories open onto
            // the inland path. Turn around the end before approaching them.
            if (e==&g.ice) {
                if (q.stair==1) e->add({329.5f,41.3f});
                e->add({330.48f,v==26 ? 44 : v});
                e->add({330.48f,stops.counter.v});
                e->add(stops.counter);
            } else {
                if (q.stair!=1) {
                    if (q.stair==2) e->add({330.48f,44});
                    e->add({329.36f,38});
                    e->add({329.19f,26});
                }
                e->add({stops.loo.u,26});
                e->add(stops.loo);
            }
        }
        Path& b=g.dip;
        b.add(g.pitch); b.add(at(q.depth,q.aisle)); b.add(at(end,q.aisle)); b.add(at(end,0));
        if (q.stair==1) { b.add({339,23.8f}); b.add({344.8f,23.7f}); b.add({349,23.5f}); }
        else { b.add(at(13.7f,0)); b.add({q.stair==0 ? 352.f : 354.f,v+1.35f*(rnd(k+5)-.5f)}); }
        group[n++]=g; people+=g.count;
    }
}
Group excursion(const Plan& p,int index,int date) {
    constexpr float outer[] = {7.8f,71.8f,14.1f,81.2f,18.9f,68.3f,5.6f,86.f,9.8f,78.2f,
                               28.6f,75.8f,16.7f,65.6f,29.8f,84.1f,12.6f,89.1f,22.2f,59.6f};
    int stair=index<4 ? index%3 : index%2 ? 2 : 1;
    int i=0;
    while (i<p.n-1 && p.group[i].stair!=stair) ++i;
    Group g=p.group[i];
    g.seed=hash(uint32_t(709*date+index+1704));
    g.purpose=index%2 ? "We're down to the water with the children." : "We're looking for shells before the bus goes.";
    g.first=0;g.count=4;g.party=Family;g.pace=1.28f;
    g.arrive=9.8f+1.52f*rnd(g.seed);
    g.pack=16.2f+.85f*rnd(g.seed+5);
    // Replace the turn towards the rug by the open path down the beach.
    auto& w=g.way;
    w.n-=3; w.length=w.at[w.n-1];
    for(int j=4;j<g.dip.n-1;++j) w.add(g.dip.points[j]);
    int row=index/3;
    float v=stair==1 ? 22.15f+row*.74f : steps[stair]-3.26f+row*1.78f;
    if(index>=4) {
        // The strolling pairs turn beyond the tips of the piles, not at the
        // last tent. Walk the bend of the shore at low water.
        v=outer[(index-4)%20];
        g.purpose=index%2 ? "We're walking up to the pier." : "I'm looking for sea glass.";
        g.party=beach::Friends;
        g.count=index%5==1 ? 1 : 2;
        g.arrive-=.36f;
        g.pack-=.3f;
        float turn=stair==1 ? 23.65f : 58.f;
        w.add({wall(turn)+18.9f,turn});
        if(v>72) w.add({wall(71)+18.9f,71});
    }
    g.pitch={wall(v)+(index<4 ? 16.1f : 18.86f)+.73f*rnd(g.seed+9),v};
    w.add(g.pitch);
    return g;
}
Visitor visit(const Group& g,int member,Day d,int limit) {
    Visitor w={};
    if (g.first+g.count>limit) return w;
    const float delay=float(member)*.92f;
    float t=(d.hour-g.arrive)*hourSeconds-delay, left=(g.pack-d.hour)*hourSeconds+delay;
    if (t<0 || left<-g.way.length/g.pace) return w;
    const auto walk=[&](const Path& path,float m,Phase phase,bool reverse){
        w.phase=phase; w.p=path.walk(m,w.yaw);
        w.metres=reverse ? path.length-m : m;
        if (reverse) w.yaw+=pi;
        w.since=w.metres/g.pace;
    };
    float age=t-g.way.length/g.pace;
    if (age<0) walk(g.way,t*g.pace,Arriving,false);
    else if (left<0) walk(g.way,g.way.length+left*g.pace,Leaving,true);
    else {
        w.p=g.pitch; w.yaw=g.angle; w.since=age;
        w.phase=age<10 ? Spread : left<12 ? Fold : Camp;
        if (w.phase!=Camp) return w;
        // A parent and a child go down together. An errand upstairs never
        // leaves a child on their own. Allow time for the whole way back.
        float start=22+float((g.seed>>4)%207);
        Errand e=(g.seed%5==0 ? Toilets : g.seed%3==0 ? Ice : Sea);
        bool pair=e==Sea && g.party==Family;
        if (member!=1 && !(pair && member==3)) return w;
        if (g.party==Pensioners && e==Sea) return w;
        const Path& path=e==Sea ? g.dip : e==Ice ? g.ice : g.loo;
        float one=path.length/g.pace, stay=e==Sea ? 78.f : 14.f, period=2*one+stay+108;
        float elapsed=age-start;
        if (elapsed<0) return w;
        float s=std::fmod(elapsed,period);
        if (s>2*one+stay || s+left<2*one+stay+12) return w;
        w.errand=e;
        if (s<one) walk(path,s*g.pace,Out,false);
        else if (s<one+stay) { w.phase=Queue; w.p=path.points[path.n-1]; w.since=s-one; }
        else walk(path,(2*one+stay-s)*g.pace,Back,true);
    }
    return w;
}
Visitor escape(const Group& g,int member,Day when,int limit,float seconds) {
    Visitor a=visit(g,member,when,limit);
    if (a.phase==Away) return a;
    float m=std::max(0.f,seconds-.72f*member)*2.92f;
    if (a.phase==Leaving) m+=a.metres;
    if (a.phase==Arriving) m+=g.way.length-a.metres;
    if (a.errand!=Home) {
        const auto& path=a.errand==Sea ? g.dip : a.errand==Ice ? g.ice : g.loo;
        float from=a.phase==Queue ? path.length : a.phase==Out ? a.metres : path.length-a.metres;
        if (m<from) {
            a.p=path.walk(from-m,a.yaw);a.yaw+=pi;
            a.phase=Back;a.metres=m;a.since=seconds;
            return a;
        }
        m-=from;
    }
    if (m>=g.way.length) return {};
    a.p=g.way.walk(g.way.length-m,a.yaw);a.yaw+=pi;
    a.phase=Leaving;a.metres=m;a.since=seconds;
    return a;
}
Lara eye() { std::lock_guard<std::mutex> lock(gate); return here; }
void publish(const Report& r) { std::lock_guard<std::mutex> lock(gate); last=r; }
int step(Lara l, Crossing* feet) {
    std::lock_guard<std::mutex> lock(gate);
    here=l; std::copy_n(last.feet,last.crossing,feet);
    return last.crossing;
}
void nearby(float x,float y,float z,float reach,Neighbours& group) {
    group.n=group.m=0;
    std::lock_guard<std::mutex> lock(gate);
    for (int i=0;i<last.n && group.n<12;++i) {
        const auto& a=last.folk[i];
        if (std::abs(y-a.y)<295 && std::hypot(x-a.x,z-a.z)<reach) group.body[group.n++]=a;
    }
    for (int i=0;i<last.walls && group.m<8;++i) {
        const auto& a=last.fence[i];
        if (std::abs(y-a.y)<315 && std::hypot(x-a.x,z-a.z)<reach+a.half) group.fence[group.m++]=a;
    }
}
const char* purpose(float x,float y,float z,float reach) {
    std::lock_guard<std::mutex> lock(gate);
    const char* answer=nullptr;
    for (int i=0;i<last.n;++i) {
        const auto& p=last.folk[i];
        float d=std::hypot(x-p.x,z-p.z);
        if (std::abs(y-p.y)<700 && d<reach) { reach=d; answer=p.purpose; }
    }
    return answer;
}
}
