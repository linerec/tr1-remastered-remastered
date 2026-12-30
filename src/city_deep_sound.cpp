#include "city_deep_sound.h"
#include "city_deep_air.h"
#include "city_tube.h"
#include <algorithm>
#include <cmath>
#include <cstring>
#if __has_include("city_deep_folk.h")
#include "city_deep_folk.h"
#endif

namespace trmod { namespace city { namespace deep {
namespace {
struct Station { const char *base, *detail; float space; };
constexpr Station stations[] = {
    {"ud_square","ud_barriers",1}, {"ud_high","ud_news",.18f},
    {"ud_south","ud_well",.94f}, {"ud_sea","ud_glass",.29f},
    {"ud_ocean","ud_wood",.68f}, {"ud_dock","ud_mast",.85f}
};
constexpr const char* pieces[] = {"kd_guitar1","kd_fiddle1","kd_box1","kd_guitar2","kd_fiddle2","kd_guitar3","kd_box2"};
constexpr const char* pa[] = {
    "kd_pa_00","kd_pa_01","kd_pa_02","kd_pa_03","kd_pa_04","kd_pa_05","kd_pa_06","kd_pa_07","kd_pa_08","kd_pa_09",
    "kd_pa_10","kd_pa_11","kd_pa_12","kd_pa_13","kd_pa_14","kd_pa_15","kd_pa_16","kd_pa_17","kd_pa_18","kd_pa_19",
    "kd_pa_20","kd_pa_21","kd_pa_22","kd_pa_23","kd_pa_24","kd_pa_25"};
float distance(Spot a, Spot b) {
    const float x = a.x-b.x, y = a.y-b.y, z = a.z-b.z;
    return std::sqrt(x*x+y*y+z*z);
}

#if !__has_include("city_deep_folk.h")
// Standalone build before the people are installed. The same list as Folk::night.
struct Landing { float at; Spot p; };
Landing footfall(int n, int line) {
    const auto unit = [](unsigned x) {
        x ^= x >> 16; x *= 0x7feb352d; x ^= x >> 15; x *= 0x846ca68b; x ^= x >> 16;
        return float(x & 65535)/65536;
    };
    const int i = n/7, j = n%7, door = (i*5+2)%8;
    const float a = 28.4f + (i==23 ? 33.f : i*1.24f+.84f*unit(i+8));
    const float x = car(door/2)+(door%2 ? kDoor : -kDoor)+(i%2 ? 1.f : -1.f)*(6-j)*.24f+(j%2 ? .11f : -.11f);
    return {a+j*(.32f+.13f*unit(47+i)), {x,Travel::floor(line)+(j==6 ? kCarFloor : .01f),Travel::track(line)+4.92f-j*.65f}};
}
#endif
}

float Sound::random() {
    seed = 1664525u*seed + 1013904223u;
    return float(seed >> 8)/16777216;
}
void Sound::cue(const char* name, Spot p, float gain, float pitch) {
    if (name && gain > .001f && hits < 16) starts[hits++] = {name,p,gain,pitch};
}

void Sound::incident(const char* name, Spot p, float level) {
    if (quiet>0 || !name || (recent && !std::strcmp(name,recent))) return;
    cue(name,p,level,.93f+.13f*random());
    recent=name;
    quiet=20.2f+random()*16;
}

// Track joints every sixty feet. Wheel centres match deep_train.py. In the
// coach keep the distance counter going across the two changes of room.
void Sound::axles(Spot centre, Spot ear, float travel, float gain, float dt, bool aboard) {
    if (gain<.04f || std::fabs(travel)<.0001f) return;
    constexpr float spacing=18.288f;
    for (int i=0;i<(aboard ? 1 : kCars);++i) {
        const float x=centre.x+(aboard ? 0 : car(i));
        for (float truck : {-5.52f,5.52f}) for (float axle : {-.852f,.852f}) {
            const float at=x+truck+axle;
            const float joint=spacing*std::round(at/spacing);
            const float fraction=(at-joint)/travel;
            if (fraction<0 || fraction>=1) continue;
            const float dx=aboard ? truck+axle : joint-ear.x;
            if (std::fabs(dx)>15) continue;
            const float weight=aboard ? .78f : 1/(1+dx*dx*.015f);
            Spot p=aboard ? Spot{ear.x+dx*.34f,ear.y-1.45f,ear.z} : Spot{joint,centre.y,centre.z};
            const int n=hits;
            cue("ud_axle",p,weight*gain*(.69f+.42f*random()),(aboard ? .67f : .86f)+.23f*random());
            if (hits>n) starts[n].wait=dt*(1-fraction);
        }
    }
}

void Sound::midnight(const Travel& t, float left) {
    const int line = t.room==High ? 2 : 1;
    const float now = t.midnight, y = Travel::floor(line), z = Travel::track(line);
    const auto crossed = [&](float s) { return left < s && s <= now; };
    if (crossed(13.7f)) cue("kd_groan",{0,y,z},.73f);
    if (now >= kGhostOpen && left < kGhostClose) {
        for (int n = 0; n < 24*7; ++n) {
            const auto f = footfall(n,line);
            if (!crossed(f.at)) continue;
            const Spot p{f.p.x,f.p.y,f.p.z};
            const bool board = n%7==6;
            cue(board ? "df_board" : "df_heel",p,.39f+.28f*random(),.89f+.2f*random());
            if (board) cue("kd_spring",p,.12f+.069f*random(),.84f+.3f*random());
        }
        for (int i = 0; i < 8; ++i) if (crossed(30+i*4.17f)) {
            const Spot paper = line==2 ? Spot{-20.26f+i*.20f,.02f,-10.82f+i*.038f}
                                       : Spot{16.85f+i*.23f,.02f,-3.47f+i*.046f};
            cue("df_flutter",paper,.098f);
        }
        if (crossed(65)) cue("df_bell",line==2 ? Spot{-18,2,-10} : Spot{16,1,-2},.68f);
    }
}

void Sound::timetable(const Travel& t, Spot ear, bool high, float dt) {
    const float h = t.hour;
    // A timetable in station time, with a separate minimum silence in real seconds even over a clock cut.
    const bool arrived = place < 0 || (place==High)!=high || place==Ride;
    if (arrived) notice = (std::max)(notice,5.f);
    notice -= dt;
    if (notice > 0 || quiet > 0 || t.night() || t.aboard || h > 21.94f) return;
    int id = -1;
    if (h >= 21.8f) id = 25;
    else if (h >= 21.59f) id = 24;
    else if (h >= 21.29f) id = 23;
    else if (h >= 21.02f) id = 22;
    else if (h >= 20.6f) id = 21;
    else {
        const int l = high ? 2 : 0;
        const Train q = t.now(l);
        if (q.phase < 6 && q.there) id = high ? 2 : 1;
        else if (q.door > .7f) id = random()<.5f ? 6 : 13;
        else if (!high && t.now(1).door>.7f) id = 7;
        constexpr int square[] = {0,4,5,8,9,10,11,14,15,16,17,18,19,20};
        constexpr int street[] = {3,4,5,6,12,13,14,17,20};
        if (id < 0 || id==last) {
            const int n = high ? 9 : 14;
            int& cursor = rotation[high ? 1 : 0];
            const int j = cursor;
            cursor = (cursor+5)%n;
            const int* choices = high ? street : square;
            id = choices[j]==last ? choices[(j+1)%n] : choices[j];
        }
    }
    if (id==last) return;
    last = id;
    const Spot horn = high ? Spot{ear.x,4,-7} : ear.y < -6 ? Spot{ear.x,-11,0} : Spot{0,12,0};
    cue(pa[id],horn,.83f);
    quiet=20.2f+random()*6;
    notice = h>=20.6f ? 28.f : h>=18.5f ? 76.f : 33+random()*12;
}

void Sound::step(const Travel& t, float people, Spot ear, float yaw, float dt, const Folk* folk) {
    count = hits = 0;
    if (t.room < 0) { *this = Sound(); return; }
    if (t.struck && !struck) cue("ub_hit",t.her,1.17f);
    struck=t.struck;
    const int first = firstLine(t.room), end = lastLine(t.room);
    const auto& station = stations[first/2];
    const bool high = t.room>=High, car = t.aboard || t.tunnel, night = t.night();
    const bool visit = t.midnight>=0 && t.midnight<kGhostGone && t.behind_gate();
    const float h = t.hour, down = high || t.tunnel ? 1 : ease((1.5f-ear.y)/17);
#if __has_include("city_deep_folk.h")
    if (folk) {
        float present = 0;
        for (const auto& a : folk->trace) {
            const float d = distance(ear,{a.p.x,a.p.y,a.p.z});
            present += 1/(1+d*d/576);
        }
        people = present/(present+26);
    }
#endif
    const float crowd = night ? 0 : clamp(people);
    const float door = car && !t.tunnel ? t.now(t.line).door : 0;
    const float outside = t.tunnel ? 0 : car ? .16f+.62f*door : 1;
    const float hall = high ? 0 : outside*(1-.92f*down);
    const float platform = outside*(.12f+.88f*down);
    const float slab = high || t.tunnel ? 1 : 1-.6f*ease((std::fabs(ear.z)-7)/15)*(1-down);
    const float dx = std::cos(yaw), dz = -std::sin(yaw);
    const auto pan = [&](Spot p) { return .84f*((p.x-ear.x)*dx+(p.z-ear.z)*dz)/(1+distance(p,ear)); };
    inside += ((car ? 1-.65f*door : 0)-inside)*clamp(dt*4);
    vault += ((high ? station.space : hall)-vault)*clamp(dt*3);
    Bed want[capacity] = {};
    const auto loop = [&](int i, const char* name, float gain, float pitch, float cut, float side, float send) {
        want[i] = {name,0x7D000010u+unsigned(i),gain,pitch,cut,side,send};
    };
    if (place<0 && quiet<=0) {
        seed^=unsigned(std::fabs(std::fmod(t.clock,9600.))*30)+unsigned(first)*104729u;
        quiet=6+random()*8;
    }
    quiet = (std::max)(0.f,quiet-dt);
    const float left = since<0 || std::fabs(t.midnight-since)>.25f ? t.midnight-dt : since;
    if (visit) {
        quiet = 27;
        const Train q = ghost(t.midnight);
        const Spot p{(high ? 1 : -1)*q.x,high ? 0 : kFloor,high ? kHighTrack : -kTrack};
        const float v = clamp(q.speed/7);
        loop(11,"kd_iron", .036f*std::sqrt(v)/(1+distance(ear,p)/32),.49f+.56f*v,3900,pan(p),.71f);
        midnight(t,left);
    } else {
        // When the people are installed the player and his hat occupy a particular slot.
        // Folk also reports the midnight footsteps, which already have a score above.
        bool busker = !folk && h>=10 && h<17 && hall>.52f;
#if __has_include("city_deep_folk.h")
        if (folk && !night) {
            busker = folk->scene[0] && !std::strcmp(folk->scene[0],"df_busker");
            for (const auto& event : folk->cues)
                if (event.sound && !car) incident(event.sound,{event.p.x,event.p.y,event.p.z},.24f);
        }
#endif
        const float open = night ? 0.f : 1.f;
        const float still = night ? .23f : 1.f;
        loop(0,station.base,.225f*still*outside,1,3400,-.26f,0);
        const float activity = first==4 || first==6 || first==10 ? still : open;
        loop(1,station.detail,.147f*activity*outside,1,2600,.38f,0);
        loop(2,"ud_crowd",.34f*std::sqrt(crowd)*outside,1,2400,-.09f,0);
        const float x = clamp(ear.x,kStairFoot,kStairTop);
        const Spot stairs{x,Travel::stair_height(x),0};
        loop(5,"kd_stairs",open*outside*(high ? .063f : .26f/(1+distance(ear,stairs)/4)),1,1900,pan(stairs),.21f);
        // Travel owns the edges. Its rail positions and names survive a change of stop.
        if (t.noise && !t.tunnel && std::strcmp(t.noise,"slam_train"))
            cue(t.noise,t.at,!std::strcmp(t.noise,"whistle_guard")?.32f:.54f);
        float pressure = 0, direction = 0;
        for (int l = first; !t.tunnel && l < end; ++l) {
            const Train q = t.now(l);
            const float a = q.phase;
            const Spot base=t.rail(l).p;
            const Spot p{clamp(ear.x,base.x+q.x-29,base.x+q.x+29),base.y+1,base.z};
            const bool mine = car && t.line==l;
            // The original slam edge arrives after closure. Start the full travel of the leaves.
            if (q.there && (mine || !car) && a>=kClose-1.1f && a-dt<kClose-1.1f)
                cue("slam_train",{clamp(ear.x,base.x-30,base.x+30),base.y+1.4f,base.z},.55f);
            const float near_ = mine ? 1 : slab*outside/(1+distance(ear,p)/12);
            const Draft air(t,l);
            const Spark spark(t,l);
            if (spark.age>=0) {
                const int id=q.serial*100+int(a-spark.age+.5f);
                if (flashed[l]!=id) { flashed[l]=id; cue("ub_spark",spark.p,.65f); }
            }
            if (!car) {
                const float eta=(t.bed==l || t.near_==l) ? t.coming : t.due(l,ear.x-base.x);
                const Warning w(eta);
                const float side=pan({air.nose,p.y,p.z});
                const float where=platform/(1+.064f*std::fabs(ear.z-base.z));
                const float approach=air.phase>kGo-9 && eta>0 && eta<9 ?
                    ease((9-eta)/2) : ease((kStop-air.phase)/2);
                const float pull=air.phase>kGo ? std::fabs(air.wind) : 0;
                const float rush=where*(w.wind*approach+pull);
                if (rush>pressure) { pressure=rush; direction=side; }
                loop(3+l%2,"ub_rail",where*approach*w.rail*.31f,.92f+.15f*w.rail,3800,side,.36f);
                loop(16+l%2,"ub_rumble",where*approach*w.rumble*.45f,.94f+.09f*w.rumble,720,side*.4f,.24f);
                if (t.bed==l && eta>0 && eta<=4 && !t.struck) {
                    const int serial=q.serial+int(a>kEvery-16);
                    if (warned[l]!=serial) { warned[l]=serial; sounded[l]=0; }
                    const Spot driver{air.nose,base.y+.91f,base.z};
                    // A late step down gets the nearer call, never both together.
                    if (eta<=2 && !(sounded[l]&4)) { cue("ub_horn",driver,1.24f,.967f); sounded[l]|=5; }
                    if (!(sounded[l]&1)) { cue("ub_horn",driver,1.13f); sounded[l]|=1; }
                    if (eta<=2.5f && !(sounded[l]&2)) { cue("ub_brake",driver,.87f); sounded[l]|=2; }
                    hold_notice(6);
                }
            }
            if (!q.there) continue;
            if (!mine) {
                const float v = clamp(q.speed/14), side = pan(p);
                const int i = l%2 || car ? 12 : 8;
                const float roll=near_*std::sqrt(v);
                loop(i,"ud_wheels",roll*.78f,.71f+.33f*v,2100+3500*down,side,.42f);
                const float drive=a<kGo ? .31f : .42f+.16f*ease((a-kGo-2.1f)*2);
                loop(i+1,"ud_motor",roll*drive,.52f+.67f*v,3200,side,.34f);
                loop(14+l%2,"ud_joint",roll*.42f,.68f+.38f*v,4700,side,.31f);
                loop(18+l%2,"ud_idle",near_*.26f*(1-v),1,1900,side,.14f);
                if (a>=dt && roll>.098f) {
                    const float travel=q.x-run(l,t.clock-dt).x;
                    axles({base.x+q.x,base.y,base.z},ear,travel,.41f*roll,dt,false);
                }
            }
        }
        // Give wheel rumble the bottom octave and let the displaced air
        // take the middle from the crowd until the nose reaches the platform.
        const float roll=clamp(want[8].gain+want[12].gain);
        want[0].gain*=1-.88f*roll;
        want[1].gain*=1-.65f*roll;
        want[2].gain*=1-.60f*pressure;
        loop(7,"ub_wind",pressure*.45f,1,4600,direction,.32f);
        if (car) {
            const Train q = t.now(t.line);
            const float speed=t.tunnel ? (t.gone>0 ? t.speed : t.pace) : q.speed;
            const float v=clamp(speed/13.6f);
            const float contact = ease((v-.015f)/.26f);
            // On the controller each notch brings a fresh group of windings in.
            const float drive = !t.tunnel && q.phase<kStop ? .12f : .28f+.19f*ease((v-.18f)*20)+.26f*ease((v-.43f)*20)+.27f*ease((v-.69f)*20);
            loop(9,"ud_motor",contact*(.14f+.23f*drive),.52f+.67f*v,1640,-.08f,.12f);
            loop(10,"ud_joint",.22f*std::sqrt(v),.68f+.38f*v,1390,.13f,.09f);
            loop(8,"ud_wheels",.49f*std::sqrt(v),.71f+.33f*v,1020,-.11f,.09f);
            loop(20,"ud_idle",.25f-.12f*v,1,1280,.06f,.12f);
            loop(7,"ub_wind",.17f*v,1,1220,.22f,.11f);
            rolling+=speed*dt;
            axles({rolling,0,0},ear,speed*dt,.32f*std::sqrt(v),dt,true);
            if (rolling>182.88f) rolling-=182.88f;
            if (t.tunnel && !t.round() && t.gone>=9 && t.gone-dt<9) cue("ud_points",ear,.32f);
            if (v>.25f && (strap-=dt)<=0) {
                incident("kd_strap",{ear.x+1,ear.y+.42f,ear.z-.5f},.15f);
                strap = 21+random()*15;
            }
        }
        if (!t.tunnel && t.room<=High) timetable(t,ear,high,dt);
        else notice = (std::max)(0.f,notice-dt);
        if (!car) {
            const Spot clock = high ? Spot{-13,4,-5} : Spot{0,13,0};
            if (previous>=0 && h>previous && h-previous<.02f) {
                if (int(previous)!=int(h)) incident("kd_hour",clock,.31f);
                if (previous<22 && h>=22) cue("kd_lattice",high ? Spot{-18,1,kHighWall} : Spot{kGates,1,0},.87f);
            }
            rolling=0;
            if (night) {
                if (quiet<=0) {
                    if (recent && !std::strcmp(recent,"kd_drip"))
                        incident("kd_door",high ? Spot{29,1,-6} : Spot{-28,1,4},.29f);
                    else incident("kd_drip",high ? Spot{-15,0,-4} : Spot{11,0,-6},.18f);
                }
            } else {
                if (quiet<=0 && roll<.09f && pressure<.15f) {
                    const float side=random()<.5f ? -1.f : 1.f;
                    const Spot p{ear.x+side*(5+random()*4),ear.y-1.4f,ear.z+1};
                    const int i=int(random()*(first==10 ? 4 : 3));
                    if (i==0 && h<21.9f) incident("ud_far",{ear.x+side*19,p.y,t.rail(first).p.z},.54f);
                    else if (i==3) incident("ud_gull",{11,21,-14},.28f);
                    else if (i==1 && crowd>.001f) incident("ud_steps",p,.21f);
                    else incident("ud_paper",p,.13f);
                }
                if (song<=0 && busker) {
                    cue(pieces[piece],{-6,1,16},1.19f);
                    piece = (piece+1)%7; song = 61;
                }
            }
        }
    }
    song = (std::max)(0.f,song-dt);
    previous = h; since = t.midnight; place = t.room;
    flow(want,visit,dt);
}
// The same train out on the line, from the first murmur of the rails to its tail lamp, and the water that is always there.
void Sound::bore(const Travel& t, int n, Spot ear, float yaw, float dt, bool hit) {
    count = hits = 0;
    if (hit && !struck) cue("ub_hit",ear,1.17f);
    struck = hit;
    inside += (0-inside)*clamp(dt*4);
    vault += (.86f-vault)*clamp(dt*3);
    const float dx = std::cos(yaw), dz = -std::sin(yaw);
    const auto pan = [&](Spot p) { return .84f*((p.x-ear.x)*dx+(p.z-ear.z)*dz)/(1+distance(p,ear)); };
    Bed want[capacity] = {};
    const auto loop = [&](int i, const char* name, float gain, float pitch, float cut, float side, float send) {
        want[i] = {name,0x7D000010u+unsigned(i),gain,pitch,cut,side,send};
    };
    float pressure = .05f, direction = 0;
    for (int b = 0; b < 2; ++b) {
        const float z = b ? -19.f : -9.f, way = b ? -1.f : 1.f, wall = std::fabs(ear.z-z) < 4.9f ? 1.f : .13f;
        const float next = tube_seconds(t,n,b,ear.x), eta = std::isfinite(next) ? next : -1.f;
        const TubeTrain q = in_tunnel(t,n,b);
        const Warning w(eta);
        const float side = pan({ear.x-way*21,ear.y,z});
        loop(3+b,"ub_rail",wall*w.rail*.34f,.92f+.15f*w.rail,3900,side,.36f);
        loop(16+b,"ub_rumble",wall*w.rumble*.48f,.94f+.09f*w.rumble,720,side*.4f,.24f);
        const float rush = wall*std::fabs(tube_draught(t,n,{ear.x,ear.y,z}));
        if (rush>pressure) { pressure = rush; direction = side; }
        if (eta>6 || eta<0) sounded[b] = 0;
        if (std::fabs(ear.z-z)<1.9f && eta>0 && eta<=4 && !hit) {           // the driver sees her in his lamps
            const Spot driver{ear.x-way*13.6f*eta,ear.y,z};
            if (eta<=2 && !(sounded[b]&4)) { cue("ub_horn",driver,1.24f,.967f); sounded[b] |= 5; }
            if (!(sounded[b]&1)) { cue("ub_horn",driver,1.13f); sounded[b] |= 1; }
            if (eta<=2.5f && !(sounded[b]&2)) { cue("ub_brake",driver,.87f); sounded[b] |= 2; }
        }
        if (!q.there) continue;
        const Spot p{clamp(ear.x,(std::min)(q.x,q.rear),(std::max)(q.x,q.rear)),ear.y,z};
        const float near_ = wall/(1+distance(ear,p)/14), v = clamp(std::fabs(q.speed)/14);
        const int i = b ? 12 : 8;
        if (q.empty) { loop(i,"kd_iron",near_*.11f,.49f+.56f*v,3900,pan(p),.71f); continue; }
        const float roll=near_*std::sqrt(v);
        loop(i,"ud_wheels",roll*.81f,.71f+.33f*v,5200*wall+600,pan(p),.42f);
        loop(i+1,"ud_motor",roll*.34f,.52f+.67f*v,3200*wall+300,pan(p),.34f);
        loop(14+b,"ud_joint",roll*.45f,.68f+.38f*v,4700*wall+500,pan(p),.31f);
        axles({(q.x+q.rear)*.5f,ear.y-1.6f,z},ear,q.speed*dt,.44f*roll,dt,false);
    }
    loop(7,"ub_wind",pressure*.54f,1,pressure<.1f ? 1700.f : 5200.f,direction,.47f);
    const float middle = ear.z>-14 ? -9.f : -19.f;
    if (n==2 || n==4) loop(0,"ud_green",.077f,1,2950,-.2f,0);
    if ((quiet-=dt)<=0 && pressure<.13f) {
        if (recent && !std::strcmp(recent,"kd_drip")) {
            if (t.night()) incident("ud_paper",{ear.x+5,ear.y-1,middle},.09f);
            else incident("ud_far",{ear.x+(random()<.5f ? -22.f : 22.f),ear.y,middle},.39f);
        } else incident("kd_drip",{ear.x+random()*17-8.5f,ear.y-.8f,middle},n==2 || n==4 ? .24f : .14f);
    }
    previous = t.hour; since = t.midnight; place = -1;
    flow(want,false,dt);
}
void Sound::flow(const Bed* want, bool visit, float dt) {
    for (int i = 0; i < capacity; ++i) {
        Bed& b = playing[i];
        const Bed& w = want[i];
        if (w.gain>0 && b.name!=w.name) { b = w; b.gain = 0; }
        if (!b.name) continue;
        const float rate = clamp(dt*(visit ? 8.f : i<5 ? 2.3f : 5.f));
        b.gain += rate*(w.gain-b.gain);
        if (w.gain>0) {
            b.pitch += rate*(w.pitch-b.pitch); b.side += rate*(w.side-b.side);
            b.cut += rate*(w.cut-b.cut); b.send += rate*(w.send-b.send);
        }
        if (b.gain>.0008f) loops[count++] = b;
        else if (w.gain<=0) b = Bed();
    }
}
} } }
