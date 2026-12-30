// Wall clock sets the appointment. Once it starts, play in real seconds,
// irrespective of how quickly the player has chosen to run the calendar.
#pragma once
#include "tide_bay.h" // JOY tide
#include "city_gl.h"
#include "city_salute.h"
#include "year_air.h"
#include <atomic>
#include <mutex>
#include <cmath>
#include "sea_glow.h"
namespace trmod { namespace moments {
enum Show { None, Dusk, Night, Beam, Dawn, Rescue, Gale, Sunrise, Mirror, Pod, Glow, Moon, Bow, Band, Stars, Sound };
inline std::atomic<int> requested{None};
struct Scene {
    double last=-1, began=0, shower=-1e6;
    float lamps=-1, rescue=-1, boat=-1, rockets=-1, wave=-1, at=44, bow=0, porpoise=-1;
    bool summer=false, music=false, plankton=false, shown_=false;
    int day=-1, show=None;
    float hour=-1;
    year::Sun sun{};
    void frame(const city::View& v) {
        if (v.seconds==last && day==v.day && hour==v.hour) return;
        const int word=requested.exchange(None);
        bool jump=last<0 || v.seconds<last || fabsf(v.hour-hour)>.08f || day!=v.day || word;
        if (day!=v.day) sun=year::sun_hours(v.day);
        if (jump) {
            if (word || v.seconds-began>1.5 || v.seconds<began) show=word;
            began=v.seconds;
            shower=-1e6;
        }
        const float t=float(v.seconds-began), dt=jump ? 0.f : float(v.seconds-last);
        if (t>(show==Glow ? 1500 : 210)) show=None;
        const float h=v.hour;
        const auto event=[&](float age,float old,float length,bool enabled,int preview,float offset) {
            if (show==preview) return t+offset;
            if (!enabled) return -10.f;
            if (!jump && old>=0) return old<length ? old+dt : length;
            if (age<0 || age>length) return -10.f;
            return age;
        };
        const int week=(v.day+2)%7;
        summer=v.day>=83 && v.day<304 && v.wind<.75f && v.rain<.3f;
        if (h<sun.rise) lamps=60;
        else if (h<sun.set) lamps=-1;
        else lamps=jump ? (h-sun.set)*90-.37f : (lamps<=-1 ? -.37f : lamps+dt);
        if (show==Dusk) lamps=t-2.7f;
        rescue=event((h-9.5f)*90,rescue,166,week==6,Rescue,-1.7f);
        boat=event((h-sun.rise+.14f)*90,boat,176,true,Dawn,16);
        // Remain alongside after unloading. The next sailing clears the mole
        // in the evening. A calendar jump can also land mid-watch.
        if (boat<0 && h>=sun.rise+1.8f && h<18) boat=176;
        if (h>=18 && h<20) boat=176+(h-18)*90;
        if (h>=20) boat=-10;
        rockets=event((h-21.5f)*90,rockets,160,v.day==241,Stars,-1.35f);
        music=(week==5 && h>=18 && h<20 && v.rain<.32f && v.wind<.72f) || show==Band;
        if (show==Glow) { seaglow::forced=1.f; shown_=true; } else if (shown_) { seaglow::forced=-1.f; shown_=false; }
        plankton=seaglow::now()>.12f;
        if (v.rain>.13f) shower=v.seconds;
        bow=show==Bow ? year::ease((90-t)/28.f) : (v.rain<.07f && v.cloud<.77f && h>sun.rise && h<sun.set ?
            year::ease(float(90+shower-v.seconds)/38)*year::ease(float(v.seconds-shower)/4) : 0);
        porpoise=show==Pod ? fmodf(t+1,24) : (v.wind<.42f && h>sun.rise && h<sun.set ?
            float(fmod(v.seconds+v.day*103,377.)) : -1.f);
        // Four sets in 64 seconds. Cross the staircase first, then neighbouring bays.
        wave=-1;
        if (show==Gale || (v.wind>.71f && tide::now()>-.35f)) {
            const float a=show==Gale ? fmodf(t+62,64) : float(fmod(v.seconds,64));
            wave=a<14 ? a : a<33 ? a-14 : a<45 ? a-33 : a-45;
            at=a<14 ? 44.f : a<33 ? 57.f : a<45 ? 27.f : 40.f;
        }
        hour=h; day=v.day; last=v.seconds;
    }
};
struct Hull { float x=0, y=0, z=0, yaw=0, wake=0; };
struct Cues {
    Hull boat, launch;
    float wave=-1, at=44, lamps=-10, drill=-10, dawn=-10, rocket=-10, pod=-1, fog=0, sec=0;
    bool band=false, rides=false, plankton=false, bell=false;
};
inline Cues shown, heard;
inline std::mutex guard;
inline float rim=0;
inline Scene scene; // render thread only
} }
