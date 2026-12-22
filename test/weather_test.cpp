// Offline test for weather.h: the player's weather and hour over the town's forecast and clock.
#include <cstdio>
#include <cmath>

#include "../src/weather.h"
#include "../src/home_land.h"

#include "../src/home_stability.h"
using namespace trmod;

static int g_fail = 0;
static void check(bool ok, const char* what) {
    printf("  [%s] %s\n", ok ? "PASS" : "FAIL", what);
    if (!ok) ++g_fail;
}
static void run(float seconds) { for (float t = 0; t < seconds; t += 0.05f) weather::tick(0.05f); }

int main() {
    {
        const auto xs = land::axis(-32,192), zs = land::axis(-24,464);
        bool grid = true, valid = true;
        for (const auto* a : {&xs,&zs})
            for (size_t i=1; i<a->size(); ++i) grid = grid && (*a)[i] > (*a)[i-1];
        for (int z=-10; z<=458; ++z)
            for (int x=-19; x<=216; ++x) {
                auto s=land::sample(float(x),float(z));
                valid = valid && s.y > -65000.f && s.y < 8000.f && s.water>=0.f && s.water<=1.f;
            }
        check(grid && xs.front() < -4000 && zs.back() > 4000, "continuous country grid through distant hills");
        check(valid, "height defined throughout the estate, city, coast and northern road");
        check(land::surfaced(51,196) && land::surfaced(42,450) && land::surfaced(-1,160) &&
              !land::surfaced(72,278) && !land::surfaced(-19,151) && !land::surfaced(30,458),
              "keep the background behind the streets, inn and A-road");
        check(land::sample(51,196).y>2560 && land::sample(42,450).y>2560 &&
              land::sample(-16,172).y>2560, "terrain stays beneath town, A-road and inn");
        check(land::sample(72,140).y>5120 && land::sample(194,210).y>5120 &&
              land::sample(-32,140).water>.9f, "river meets valley and sea remains open");
        check(land::sample(-44,196).y<0 && land::sample(106,380).y<0,
              "hills on the exposed west side and beyond the road");
    }
    {
        weather::Fleet f{};
        f.count=1;
        f.boarded_item=f.car[0].item_idx=12;
        f.car[0].rear=1020.f;
        check(weather::driving_cover(f,0,-3000)==0, "no fade on an empty road");
        f.count=2;
        auto& other=f.car[1];
        other.item_idx=13;
        other.z=-2100;
        check(weather::driving_cover(f,0,-3000)==1020, "rear car fades behind the bumper");
        other.x=1300;
        check(weather::driving_cover(f,0,-3000)==0, "passing car stays visible in adjacent lane");
        other.x=0; other.z=2100;
        check(weather::driving_cover(f,0,-3000)==0, "front car is not in the chase view corridor");
        other.z=-2100; other.y=-1400;
        check(weather::driving_cover(f,0,-3000)==0, "traffic on another level stays opaque");
    }
    {
        float view[12]{}, previous[12]{};
        view[11]=360.f;
        check(stable::recent_sky(1,view,previous) && stable::recent_sky(2,view,previous) &&
              !stable::recent_sky(3,view,previous),"sky survives a missed draw but expires");
        view[2]=.25f;
        check(!stable::recent_sky(1,view,previous),"a fast turn cannot reuse the old sky");
        view[2]=0.f; view[3]=4000.f;
        check(!stable::recent_sky(1,view,previous),"a teleport cannot reuse the old sky");
        {
            stable::HomeHD evidence;
            stable::World w;
            bool ok=!evidence.resolve(true,false) && evidence.resolve(true,true);
            for (int i=0;i<180;++i) {
                ok &= w.sample(true,evidence.resolve(true,i==0),i/60.);
                evidence.finish(true,true);
            }
            check(ok && !evidence.resolve(false,false),"actual room draws outlast a stale flag, only at Home");
            evidence.finish(true,false);
            check(!evidence.resolve(true,false) && w.sample(true,false,3.) &&
                  !w.sample(true,false,3.26),"missing rooms cannot sustain their own evidence");
            evidence.finish(true,true);
            evidence.finish(false,true);
            check(!evidence.resolve(true,false),"no stale submission on re-entry");
        }
        for (int fps : {30, 40, 60, 120, 144}) {
            stable::World world;
            bool steady = !world.sample(true,false,0.) && world.sample(true,true,.1);
            // Long enough to defeat the previous two-frame grace even at 30 Hz.
            for (int i=0; i*5<fps; ++i) steady &= world.sample(true,false,1.+double(i)/fps);
            steady &= world.sample(true,true,1.21) && world.sample(true,false,2.)
                   && world.sample(true,false,2.24) && !world.sample(true,false,2.26);
            check(steady,"short HD dropout survives, continuous classic mode turns weather off");
            check(world.sample(true,true,3.) && !world.sample(false,true,3.01)
                  && !world.sample(true,false,3.02),"level exit resets weather readiness immediately");

            stable::WeatherChoice choice;
            const int snow=weather::Snow, clear=weather::Clear;
            steady=choice.sample(snow,true,0.)==snow;
            for (int i=0;i<fps;++i) {
                const double t=double(i)/fps;
                const int mode=(t>=.1 && t<.21) || (t>=.5 && t<.62) ? clear : snow;
                steady &= choice.sample(mode,true,t)==snow;
            }
            check(steady,"recurring brief clear requests cannot erase snow");
            check(choice.sample(clear,true,1.)==snow && choice.sample(clear,true,1.17)==clear
                  && choice.sample(snow,false,1.18)==snow,"a sustained choice commits; normal fades start immediately");
        }
        {
            stable::WeatherChoice choice;
            weather::set_speed(3);
            weather::set_strength(.3f);
            weather::set(weather::Snow);
            weather::tick(.025f,choice.sample(weather::mode(),true,0.));
            weather::shower()=1.f;
            bool steady=true;
            for (int f=1;f<=30;++f) {
                weather::set_mode(f<5?weather::Clear:(f>=10 && f<14?weather::kAuto:weather::Snow));
                weather::tick(.025f,choice.sample(weather::mode(),true,f*.025));
                steady &= weather::snow()==.3f && weather::snow_cover()==.3f && weather::effective(0).rate==0.f;
            }
            check(steady,"transient clear and scripted auto cannot change ground or sky during snow");
            weather::shower()=-1.f;
            weather::clear_ground();
            weather::set_speed(1);
            weather::set_strength(1.f);
        }
        stable::Shelter s;
        bool steady = s.sample(0,0,true)==0;
        for (int i=0;i<180;i++) steady &= s.sample(i%3-1,.033,false)==0;
        check(steady,"air seams and unknown cells keep the exterior veil");
        s.sample(1,.04,false);
        const float f = s.sample(1,.04,false);
        check(f>0 && f<.11f, "persistent doorway fades rather than cutting");
        for (int i=0;i<30;i++) s.sample(1,.02,false);
        check(s.amount==1 && s.sample(-1,.05,false)==1 && s.sample(0,.05,false)==1,
              "indoors stays sheltered through one bad frame");
        check(s.sample(0,.02,true)==0,"a real camera cut resets shelter");
    }
    printf("weather_test\n");
    weather::feed(0, 0);
    weather::set_mode(weather::kAuto);
    run(5);
    check(weather::rain() == 0 && weather::wet() == 0 && weather::kind() == weather::Clear, "auto with a dry forecast is clear");

    weather::set(weather::Rain);
    run(2);
    check(weather::rain() > 0.3f && weather::rain() < 1.0f, "rain comes on over a few seconds");
    check(weather::wet() < 0.2f, "the ground lags the rain");
    run(30);
    check(weather::rain() == 1.0f && weather::wet() == 1.0f, "soaked after half a minute");
    check(weather::effective(0).rate == 1.0f && weather::effective(0).wet == 1.0f, "the renderer sees the chosen rain");

    weather::set(weather::Clear);
    run(10);
    check(weather::rain() == 0 && weather::wet() > 0.7f, "the rain stops, the ground is still wet");
    run(100);
    check(weather::wet() == 0, "dry after a minute and a half");

    weather::set(weather::Snow);
    run(20);
    check(weather::snow() == 1.0f && weather::snow_cover() > 0.2f && weather::snow_cover() < 0.6f, "snow settles slowly");
    check(weather::rain() == 0 && weather::kind() == weather::Snow, "no rain while it snows");
    run(40);
    check(weather::snow_cover() == 1.0f, "a full cover in under a minute");
    weather::set(weather::Rain);
    run(30);
    check(weather::snow_cover() == 0 && weather::wet() > 0.5f, "rain washes the snow away and leaves the ground wet");

    weather::set_mode(weather::kAuto);
    weather::feed(0.8f, 0.6f);
    run(10);
    check(std::fabs(weather::rain() - 0.8f) < 0.01f && std::fabs(weather::wet() - 0.6f) < 0.01f, "auto follows the forecast");
    weather::shower() = 0.25f;
    check(weather::effective(0).rate == 0.25f, "in auto, a scene's own shower applies");
    weather::override_mode().store(weather::Mode::Shower);
    check(weather::effective(0).rate == 1.0f, "in auto, test override applies");

    // Explicit player choices (Clear, Rain, Snow) always win over scripted showers and test overrides.
    weather::set(weather::Clear);
    weather::set_speed(3);
    run(0.1f);
    check(weather::effective(0).rate == 0.0f && weather::rain() == 0.0f && weather::snow() == 0.0f,
          "clear stops rain and snow even with a scripted shower and test override");

    weather::set_strength(0.3f);
    weather::set(weather::Rain);
    run(0.1f);
    check(std::fabs(weather::effective(0).rate - 0.3f) < 0.01f && weather::snow() == 0.0f,
          "chosen rain strength wins over scripted shower and test override");

    weather::set_strength(0.5f);
    weather::set(weather::Snow);
    run(0.1f);
    check(weather::effective(0).rate == 0.0f && std::fabs(weather::snow() - 0.5f) < 0.01f,
          "chosen snow suppresses scripted shower rain");

    // Clear with natural speed: falling snow stops while lying snow melts gradually.
    weather::set_speed(1);
    weather::set_strength(1.0f);
    run(20);
    check(weather::snow() == 1.0f && weather::snow_cover() > 0.2f, "snow settled before clearing");
    weather::set(weather::Clear);
    run(6);
    check(weather::snow() == 0.0f && weather::effective(0).rate == 0.0f && weather::snow_cover() > 0.1f,
          "clear stops falling snow while lying snow melts");
    weather::clear_ground();
    weather::shower() = -1.f;
    weather::override_mode().store(weather::Mode::Auto);

    check(weather::light_ticks(1234) == 1234, "auto hour: the town's clock");
    weather::set_time_choice(2);
    run(1);
    check(std::fabs(daylight::sample(weather::light_ticks(0)).hour - 12.5f) < 0.05f, "noon holds the light at half past twelve");
    weather::set_time_choice(4);
    run(0.5f);
    const float mid = daylight::sample(weather::light_ticks(0)).hour;
    check(mid > 12.5f && mid < 23.f, "the hour moves towards the new choice");
    run(5);
    check(daylight::sample(weather::light_ticks(0)).night == 1.0f, "night is dark");
    weather::set_time_choice(1);
    run(5);
    check(std::fabs(daylight::sample(weather::light_ticks(0)).hour - 7.f) < 0.05f, "morning the short way round midnight");
    weather::exposure() = 90 * 60;
    check(weather::light_ticks(5) == 90 * 60, "a scene's own hour comes first");
    weather::exposure() = -1;
    weather::set_time(-1);
    run(0.1f);
    check(weather::light_ticks(77) == 77, "back to the clock");

    printf(g_fail ? "FAILED: %d\n" : "ALL PASS\n", g_fail);
    return g_fail ? 1 : 0;
}
