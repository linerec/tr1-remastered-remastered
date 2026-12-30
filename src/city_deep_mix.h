// Station end of city_mix. The listening walk and rooms_hear use the same voices, attenuation and echoes.
#pragma once
#include "city_deep_sound.h"
#include "city_deep_air.h"
#include "city_mix.h"
#include <algorithm>
#include <cstring>

namespace trmod { namespace city { namespace deep {
struct StationMix {
    struct Ring {
        citymix::Play play;
        Spot at;
        float left = 0, level = 0, reach = 0, limit = 0;
        bool fixed = false, music = false, horn = false;
        int room = -1, cab = -1;
    };
    Ring active[24];
    unsigned serial = 0;
    const citymix::Bank* lower = nullptr;
    const citymix::Bank* source = nullptr;
    bool visiting = false;

    void add(const Sound& sound, const Travel& t, Spot ear, float yaw, float dt, citymix::Scene& s, const citymix::Bank& bank) {
        if (source != &bank || lower != s.deep) { *this = StationMix(); source = &bank; lower = s.deep; }
        const bool ghost = t.behind_gate() && t.midnight>=0 && t.midnight<kGhostGone;
        if (ghost && !visiting) for (auto& r : active) r.left = 0;
        visiting = ghost;

        // Shut out the street. Keep her own feet and local interactions, including the lift doors.
        int keep = 0;
        for (int i = 0; i < s.count; ++i) {
            const auto& p = s.play[i];
            if (p.bus==citymix::Feet || (!ghost && p.bus==citymix::Things && !(p.flags&citymix::Loop)
                    && (p.key & 0xf0000000u)!=0x50000000u && p.gain>.001f && keep<10))
                s.play[keep++] = p;
        }
        s.count = keep;
        s.wind = {};
        auto& room = s.room;
        const float space = (.43f+.57f*sound.vault)*(1-.92f*sound.inside);
        room.tail = .42f+space*3.07f;
        room.wet = .10f+space*.28f;
        room.cut = 4300; room.bright = 3050-950*space;
        constexpr float ms[] = {11,22,32,47,74,88,115,148};
        for (int i = 0; i < citymix::kTaps; ++i)
            room.tap[i] = {ms[i]*.001f*(.16f+space*.84f),(.235f-.021f*i)*(.45f+.55f*space),(i%2 ? .83f : -.83f)*(1-.062f*i)};

        for (int i = 0; i < sound.count && s.count<citymix::kPlays; ++i) {
            const Bed& b = sound.loops[i];
            auto src=s.find(bank,b.name);
            // JOY sound. Public installations have the earlier station beds.
            if (!src) {
                const char* fallback = nullptr;
                if (!std::strcmp(b.name,"ud_wheels")) fallback="kd_rolling";
                else if (!std::strcmp(b.name,"ud_motor")) fallback="kd_motors";
                else if (!std::strcmp(b.name,"ud_idle")) fallback="kd_vent";
                else if (!std::strcmp(b.name,"ub_wind")) fallback="kd_wind";
                else if (!std::strcmp(b.name,"ud_crowd")) fallback="kd_half";
                else if (b.key==0x7D000010u) fallback="kd_platform";
                else if (b.key==0x7D000011u) fallback="kd_air";
                if (fallback) src=s.find(bank,fallback);
            }
            if (!src) continue;
            const auto& group=src.group();
            auto& p = s.play[s.count++];
            p = citymix::Play();
            p.key = b.key; p.clip = uint16_t(group.first); p.flags = uint8_t(group.flags|src.flag);
            p.bus=citymix::Beds;
            p.gain = b.gain*group.level; p.pitch = b.pitch; p.side = b.side; p.cut = b.cut;
            // Distant feet, ventilation and room tone already have their space.
            p.send = b.key<=0x7D000012u ? 0.f : b.send*.52f;
        }
        for (int i = 0; i < sound.hits; ++i) {
            const Strike& a = sound.starts[i];
            const bool horn = !std::strncmp(a.name,"kd_pa_",6);
            char name[] = "kd_horn_00";
            if (horn) { name[8] = a.name[6]; name[9] = a.name[7]; }
            const auto src=s.find(bank,horn ? name : a.name);
            if (!src) continue;
            const auto& group=src.group();
            Ring* slot = nullptr;
            for (auto& r : active) if (r.left<=0) { slot = &r; break; }
            if (!slot) continue;
            Ring& r = *slot;
            r = Ring();
            auto& p = r.play;
            p.key = 0x7E000000u | (++serial & 0xffffff);
            p.clip = uint16_t(group.first+serial%group.count); p.pitch = a.pitch;
            p.flags=src.flag;
            const auto& clip = src.bank->clip(p.clip);
            p.wait = a.wait;
            r.left = float(clip.frames)/float(clip.rate)/a.pitch+a.wait;
            r.horn = horn;
            r.music = r.left>35;
            r.level = a.gain*group.level*(ghost?.049f:1);
            r.limit = group.reach;
            r.at = a.at; r.room = t.room;
            if (!std::strcmp(a.name,"ub_horn") || !std::strcmp(a.name,"ub_brake")) r.cab=t.bed;
            r.fixed = t.tunnel || !std::strcmp(a.name,"kd_strap");
            r.reach = r.music ? 4.5f : ghost ? 16.f : horn ? 33.f : group.near_+3;
            p.send = horn || !std::strcmp(a.name,"ud_far") || !std::strcmp(a.name,"whistle_guard") ? 0.f :
                     r.fixed ? .09f : ghost ? .55f : .31f;
        }
        const float c = std::cos(yaw), sn = std::sin(yaw);
        for (auto& r : active) {
            if (r.left<=0) continue;
            if (r.room!=t.room && (r.room>=High || t.room>=High) && !r.fixed) { r.left = 0; continue; }
            if (r.cab>=0) r.at.x=Draft(t,r.cab).nose;
            const float x = r.at.x-ear.x, y = r.at.y-ear.y, z = r.at.z-ear.z;
            const float d = r.fixed ? 0.f : std::sqrt(x*x+y*y+z*z);
            auto& p = r.play;
            const float gain = r.level*r.reach/(std::max)(d,r.reach);
            const float fade = ease(r.left/(r.music ? .5f : .03f));
            p.gain = gain*fade*ease((r.limit-d)/(.35f*r.limit))*(r.music ? sound.vault : 1.f);
            p.cut = 13600/(1+d*.034f);
            p.side = r.fixed ? .08f : .91f*(x*c-z*sn)/(1+d);
            p.ahead = r.fixed ? 1.f : (x*sn+z*c)/(1+d);
            if (s.count<citymix::kPlays) s.play[s.count++] = p;
            r.left -= dt;
        }
    }
};
} } }
