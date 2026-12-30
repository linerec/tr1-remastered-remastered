#pragma once
#include "city_deep_plan.h"
#include <vector>
#include <cstring>
#include <cstdlib>

namespace trmod { namespace city { namespace deep {
struct Spot { float x = 0, y = 0, z = 0; };
struct SiteMark { Spot p; float yaw = 0; };
struct TrackBed {
    Spot p;
    float lo = -32, hi = 32, side = 1, gap = 1.7f;
    bool both = false;
    bool by(float x) const { return x >= lo && x <= hi; }
    bool opens(float z) const { return both || z*side >= 0; }
};
enum Queue { Stand, Lean, Sit, Stall, Busk, Sweep, Guard, Barrier, Queues };
struct Layout {
    TrackBed rails[2];
    struct Stair { Spot foot, top; };
    Stair stairs[8] = {};
    std::vector<SiteMark> belt, clocks, seal, places[Queues];
    SiteMark landing;
    int tracks = 0, edges = 0, ends = 0;
    void read(const char* key, Spot p, float degrees) {
        const SiteMark m{p,degrees*.01745329252f};
        const auto is = [=](const char* s) { return !std::strncmp(key,s,std::strlen(s)); };
        if (is("track_") && (key[6]=='0' || key[6]=='1')) {
            const int i = key[6]-'0';
            if ((i ? -1 : 1)*std::sin(m.yaw)>.99f) { rails[i].p=p; tracks|=1<<i; }
        } else if (is("edge_") && (key[5]=='0' || key[5]=='1')) {
            const int i=key[5]-'0';
            if (key[6]=='b') { rails[i].hi=p.x; ends|=1<<i; }
            else { rails[i].lo=p.x; rails[i].side=p.z; edges|=1<<i; }
        } else if (is("esc_") && key[4]>='0' && key[4]<'8') {
            auto& a=stairs[key[4]-'0'];
            if (std::strstr(key,"_top")) a.top=p;
            if (std::strstr(key,"_foot")) a.foot=p;
        } else if (is("belt_")) {
            const int i=std::atoi(key+5);
            if (i>=0 && i<256) { if (int(belt.size())<=i) belt.resize(i+1); belt[i]=m; }
        } else if (is("clock_")) clocks.push_back(m);
        else if (is("seal_")) seal.push_back(m);
        else if (!std::strcmp(key,"steps") || !std::strcmp(key,"arrival")) landing=m;
        else {
            constexpr const char* names[]={"stand_","lean_","sit_","stall_","busk_","sweep_","guard_","barrier_"};
            for (int i=0;i<Queues;++i) if (is(names[i])) { places[i].push_back(m); break; }
        }
    }
    bool finish(int mask=3) {
        if ((tracks & edges & ends & mask)!=mask) return false;
        for (int i=0;i<2;++i) if (mask & (1<<i)) {
            TrackBed& a=rails[i];
            a.gap=std::fabs(a.side-a.p.z);
            a.side=a.side<a.p.z ? -1.f : 1.f;
            if (a.hi<a.lo) std::swap(a.hi,a.lo);
            if (a.gap<1.4f || a.gap>2 || a.hi-a.lo<55) return false;
        }
        return true;
    }
};
} } }
