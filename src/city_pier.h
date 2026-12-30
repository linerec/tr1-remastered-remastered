// The Pavilion shares the pier's axes. No room change on either threshold.
#pragma once
#include <algorithm>
#include <atomic>
#include <cmath>
#include "action_key.h"
#include "city_moves.h"
#include "city_people.h"
#include "city_walls.h"
#include "city_quay.h"
#include "lock_walls.h" // VENICE lock
#include "seaplane_walls.h" // JOY seaplane
#include "dagger_play.h" // DAGGER play

namespace trmod { namespace pier {
enum Part { Drop, Console, Silver, Key, Spots, Lever, Hatch, Flash, Night, Lamps, Parts };
struct Plan {
    float x, y, z, c, s;
    unsigned lamp, part[Parts];
    float X(float u, float v) const { return x + 434 * (c*u + s*v); }
    float Z(float u, float v) const { return z + 434 * (s*u - c*v); }
};
inline const Plan* plan() {
    size_t bytes = 0;
    const auto* p = static_cast<const Plan*>(city::section("PIER", bytes));
    return bytes == sizeof(Plan) ? p : nullptr;
}
struct Works {
    bool key = false, up = false, open = false, reveal = false;
    int photo = 0, close = 0;
    std::atomic<bool> gone{false}, lights{false}, spin{false}, flash{false};
    std::atomic<float> trap{0}, curtain{0}, organ{-1.68f}, night{0}, angle{0};
};
inline Works w;
struct Label { const wchar_t *en, *ko; };
inline Label hint{};
inline float towards(float from, float to, float step) {
    return from < to ? (std::min)(from+step,to) : (std::max)(from-step,to);
}
enum Use { Take, Turn, Light, Motor, Release, Fly, Secret, Picture };
inline const wchar_t* tick(float x, float y, float z, float yaw, bool free, bool pressed, bool ko) {
    hint = {};
    if ((x < 390*1024 || z > 112*1024) && !w.photo && !w.close) return nullptr;
    const Plan* p = plan();
    if (!p) return nullptr;
    const float u = ((x-p->x)*p->c+(z-p->z)*p->s)/434, v = ((x-p->x)*p->s-(z-p->z)*p->c)/434, h = (y-p->y)/434;
    if (w.close && --w.close == 0 && std::abs(u-32)<1.4f && std::abs(v)<1.5f) w.close = 15;
    w.trap = towards(w.trap,w.close ? 2.08f : 0.f,.19f);
    if (!w.up || std::abs(u-24.8f)>1.1f || std::abs(v)>2.15f || h>2.4f)
        w.organ = towards(w.organ,w.up ? .24f : -1.68f,.042f);
    if (silk::built(silk::house)) w.open=true; // DAGGER play
    if (w.open || std::abs(u-27)>.7f || std::abs(v)>8)
        w.curtain = towards(w.curtain,w.open ? 5.75f : 0.f,.072f);
    if (w.reveal || std::abs(u-35)>.7f || std::abs(v)>4.7f)
        w.night = towards(w.night,w.reveal ? 5.f : 0.f,.09f);
    if (w.spin) w.angle = std::fmod(w.angle+.021f,6.2831853f);
    if (w.photo) --w.photo;
    w.flash = w.photo > 0 && w.photo <= 4;
    if (silk::held) return nullptr; // DAGGER play
    if (!free || u < 0 || u > 38 || std::abs(v)>16) return nullptr;
    struct Point { Use use; float u, v, h, reach; Label label; };
    const Point points[] = {
        {Take,32.04f,9.1f,2.58f,1.55f,{L"Take the organ key",L"\uc624\ub974\uac04 \uc5f4\uc1e0 \uc90d\uae30"}},
        {Turn,25.29f,-2.16f,.22f,1.45f,w.up ? Label{L"Lower the organ",L"\uc624\ub974\uac04 \ub0b4\ub9ac\uae30"} : Label{L"Turn the organ key",L"\uc624\ub974\uac04 \uc5f4\uc1e0 \ub3cc\ub9ac\uae30"}},
        {Light,30.65f,-9.62f,2.58f,1.4f,{L"Switch the footlights",L"\ubb34\ub300 \uc870\uba85 \uc804\ud658"}},
        {Motor,30.65f,-10.28f,2.58f,1.4f,{L"Switch the mirror ball",L"\ubbf8\ub7ec\ubcfc \uc804\ud658"}},
        {Release,32,0,2.58f,.81f,{L"Drop through the trap",L"\ubb34\ub300 \uc544\ub798\ub85c \ub0b4\ub824\uac00\uae30"}},
        {Fly,29.8f,3.42f,2.58f,1.55f,w.open ? Label{L"Lower the safety curtain",L"\ubc29\ud654\ub9c9 \ub0b4\ub9ac\uae30"} : Label{L"Raise the safety curtain",L"\ubc29\ud654\ub9c9 \uc62c\ub9ac\uae30"}},
        {Secret,34.91f,0,2.58f,1.65f,{L"Pull the moon cord",L"\ub2ec\uc758 \uc904 \ub2f9\uae30\uae30"}},
        {Picture,8.1f,-5,.22f,.74f,{L"Pose for the pier camera",L"\uae30\ub150 \uc0ac\uc9c4 \ucc0d\uae30"}}
    };
    for (const auto& a : points) {
        if (a.use==Fly && silk::built(silk::house)) continue; // DAGGER play
        const int id = 1905 + int(a.use);
        const float d = std::hypot(u-a.u,v-a.v);
        if (std::abs(h-a.h)>.54f || d>a.reach || (a.use==Take && w.key) ||
            (a.use==Release && w.trap>.01f) || (a.use==Picture && (u<8.12f || w.photo || std::abs(v+5)>.37f)) ||
            (a.use==Secret && !w.open)) continue;
        actkey::claim(actkey::Machine,id,actkey::off_by(yaw,p->X(a.u,a.v)-x,p->Z(a.u,a.v)-z),d);
        if (!actkey::mine(actkey::Machine,id)) continue;
        hint = a.label;
        if (!pressed) continue;
        Label answer{L"Click.",L"\ub538\uae4d."};
        switch (a.use) {
        case Take: w.key = true; w.gone = true; answer = {L"The brass key fits the lock below the stage.",L"\ubb34\ub300 \uc544\ub798 \uc790\ubb3c\uc1e0\uc5d0 \ub9de\ub294 \ud669\ub3d9 \uc5f4\uc1e0\ub2e4."}; break;
        case Turn:
            if (!w.key) answer = {L"The key hangs in the wings by the ropes.",L"\ubb34\ub300 \uc606 \ubc27\uc904 \uadfc\ucc98\uc5d0 \uc5f4\uc1e0\uac00 \uac78\ub824 \uc788\ub2e4."};
            else w.up = !w.up;
            break;
        case Light: w.lights = !w.lights; break;
        case Motor: w.spin = !w.spin; break;
        case Release: w.close = 132; break;
        case Fly: w.open = !w.open; break;
        case Secret: w.reveal = !w.reveal; break;
        case Picture: w.photo = 55; answer = {L"Hold still, Captain!",L"\uc120\uc7a5\ub2d8, \uc6c0\uc9c1\uc774\uc9c0 \ub9c8\uc138\uc694!"}; break;
        }
        return ko ? answer.ko : answer.en;
    }
    return nullptr;
}

// These are the same temporary outlines as the other working machinery.
template<class F> inline void outlines(float x,float z,float low,float high,F add) {
    quay::outlines(x,z,low,high,add);
    lock::outlines(x,z,low,high,add); // VENICE lock
    seaplane::outlines(x,z,low,high,add); // JOY seaplane
    if (x<415*1024 || x>440*1024 || z>93*1024 || z<69*1024) return;
    const Plan* p = plan();
    if (!p) return;
    auto box = [&](int id,float a,float b,float c,float d,float e,float f) {
        b = p->y+434*b; e = p->y+434*e;
        if (low>=e || high<=b) return;
        cityphys::walls::Outline o{};
        o.index = -1905-id; o.kind = 2; o.matter = 10;
        o.low = b; o.high = e; o.n = 4;
        for (int i=0;i<4;++i) {
            const float u = i<2 ? a : d, v = i==0 || i==3 ? c : f;
            o.x[i] = p->X(u,v)-x; o.z[i] = p->Z(u,v)-z; o.cover[i] = -1e9f;
        }
        cityphys::walls::normals(o);
        add(o);
    };
    silk::obstacles(((x-p->x)*p->c+(z-p->z)*p->s)/434,((x-p->x)*p->s-(z-p->z)*p->c)/434,box); // DAGGER play
    const float t = w.trap, h = w.curtain, o = w.organ, n = w.night;
    if (t<2.f) box(0,31+t,2.41f,-1.1f,33,2.58f,1.1f);
    box(1,27,2.58f+h,-7.71f,27.16f,8.26f+h,7.71f);
    box(2,24.22f,o,-1.78f,25.38f,o+1.86f,1.78f);
    box(3,34.93f,2.58f+n,-4.3f,35.07f,7.43f+n,4.3f);
}


template<class World> inline void gather(World& world, int room, float x, float z, float low, float high) {
    outlines(x,z,low,high,[&](const auto& o) {
        if (world.cands>=room) return;
        auto& q = world.cand[world.cands++];
        q.soft = q.off = false; q.slot = -1; q.o = o;
    });
}
template<class F> inline void ray(const float* a,const float* d,float& best,float* n,F take) {
    outlines(a[0],a[2],-1e9f,1e9f,[&](auto o) {
        for (int j=0;j<o.n;++j) { o.x[j] += a[0]; o.z[j] += a[2]; }
        if (cityphys::walls::pierce(o,a,d,best,n)) take(o.matter,o.index);
    });
}

// Render thread. The people pass can precede the machinery pass by one picture.
inline bool nearby = false;
inline float hour = 0, seconds = 0;
inline void draw(std::vector<city::Moving>& out, const city::Moves& view) {
    nearby = false;
    if (view.ex < 370*1024 || view.ez > 135*1024) return;
    const Plan* p = plan();
    if (!p) return;
    const float d = std::hypot(view.ex-p->x,view.ez-p->z);
    if (d>108*434) return;
    nearby = d<78*434;
    hour = view.hour; seconds = float(view.seconds);
    const float yaw = -std::atan2(p->s,p->c);
    const auto put = [&](Part slot,float x,float y,float z,float a=0,float tilt=0) {
        city::Moving m{};
        m.p[0] = p->X(x,z); m.p[1] = p->y+434*y; m.p[2] = p->Z(x,z);
        const float si = std::sin((yaw+a)*.5f), co = std::cos((yaw+a)*.5f);
        m.q[0] = si*std::sin(tilt); m.q[1] = si*std::cos(tilt);
        m.q[2] = co*std::sin(tilt); m.q[3] = co*std::cos(tilt);
        m.scale = 1; m.mesh = p->part[slot]; m.tint = 0xffffffffu;
        out.push_back(m);
    };
    put(Drop,27,2.58f+w.curtain,0);
    put(Night,35,2.58f+w.night,0);
    if (w.trap<2.f) put(Hatch,32+w.trap,w.trap>0 ? 2.553f : 2.58f,0);
    put(Console,24.8f,w.organ,0);
    put(Silver,15,6.36f,0,w.angle);
    if (!w.gone) put(Key,32.04f,3.92f,9.1f);
    put(Lever,30.68f,3.76f,-9.62f,1.570796f,w.lights ? 1.57f : 0.f);
    put(Lever,30.68f,3.76f,-10.28f,1.570796f,w.spin ? 1.57f : 0.f);
    if (w.flash) put(Flash,5.61f,1.98f,-5);
    if (w.lights) {
        put(Lamps,25.67f,2.62f,0);
        put(Spots,15,.29f,0,w.angle);
    }
    static int last = -1;
    const int mode = w.flash ? 2 : w.lights ? 1 : 0;
    if (mode != last) {
        city::lamp_power(p->lamp,mode==2 ? -9.f : mode ? -3.7f : 1.4f);
        last = mode;
    }
}

#include "dagger_play_guests.inl" // DAGGER play
inline void guests(const city::Person*& list, unsigned& n) {
    using namespace city;
    if (!nearby || n+14>kPeople) return;
    const Plan* p = plan();
    if (!p) return;
    static Person with_guests[kPeople];
    if (n) std::copy_n(list,n,with_guests);
    list = with_guests;
    const auto add = [&](float x,float y,float z,float a,Act act,const char* kind,unsigned seed,uint8_t fl=0) {
        auto& q = with_guests[n++];
        q = {};
        q.look = uint16_t(people_look(kind,seed));
        q.now.p[0] = p->X(x,z); q.now.p[1] = p->y+434*y; q.now.p[2] = p->Z(x,z);
        q.now.act = q.before = uint8_t(act);
        q.now.flags = fl;
        q.now.yaw = a; q.now.since = seconds+float(seed%9); q.was = q.now;
    };
    if (hour>5 && hour<22) {
        add(42.23f,0,6,1.64f,ActRail,"oldman",1905);
        add(42.23f,0,-5,1.64f,ActWait,"docker",1927);
    }
    if (stalls(p,with_guests,n,add)) return; // DAGGER play
    if (hour>=14 && hour<17) {
        for (unsigned i=0;i<3;++i) {
            const float u = 13+float(i)*2, v = 4*float(i)-4;
            add(u,.23f,v-.38f,3.14f,ActDance,"woman",890+i);
            add(u,.23f,v+.38f,0.0f,ActDance,"man",915+i);
        }
        // Two musicians on the Pavilion stage and tea-dance patrons beside the floor.
        add(31.5f,.85f,-1.8f,-1.57f,ActChair,"oldman",940);
        add(31.5f,.85f,1.8f,-1.57f,ActHandsOn,"man",945);
        add(9.2f,.23f,-10.2f,0.2f,ActTableDrink,"oldwoman",950,PersonMug);
        add(9.2f,.23f,10.2f,2.9f,ActTableTalk,"woman",955);
    }
}
} }
