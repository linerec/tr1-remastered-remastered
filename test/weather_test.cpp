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
        float top = 0;
        for (int z=-1200; z<=2200; z+=7)
            for (int x=-1500; x<=1500; x+=7) {
                auto s=land::sample(float(x),float(z));
                valid = valid && s.y > -65000.f && s.y < 8000.f && s.water>=0.f && s.water<=1.f;
                if (land::outside(float(x),float(z),-112,-56,332,1000) < 200.f && 2560.f - s.y > top) top = 2560.f - s.y;
            }
        check(grid && xs.front() < -4000 && zs.back() > 4000, "continuous country grid through distant hills");
        check(valid, "height defined to the horizon");
        check(top < 12000.f, "no mountain looks over the roofs of Kingsmere");
        check(land::sample(240,60).y>5120 && land::sample(240,210).y>5120 && land::sample(200,1300).y>5120, "the sea stays open in the east");
        // With the level's own field: the same ground at its samples, and no step where it ends.
        country::Field f;
        f.x0=-112; f.z0=-56; f.nx=657; f.nz=1113; f.sub=2;
        f.h.assign(size_t(f.nx)*f.nz,1234);
        f.kind.assign(f.h.size(),country::Grass);
        f.kind[size_t((-60-f.x0)*2)*f.nz+(140-f.z0)*2]=country::Water;
        check(land::sample(-80,300,&f).y==2560.f-1234.f && land::sample(20,300,&f).y>2560.f-1234.f, "the field is the ground where it reaches, a step lower under the rooms");
        check(land::sample(-60,140,&f).water==1.f && land::sample(-59,140,&f).water==0.f, "the brook runs on past the last hedge");
        bool joined = true;
        for (int z=-40; z<480; ++z) {
            float last=land::sample(-112,float(z),&f).y;
            for (int x=-113; x>-240; --x) { const float y=land::sample(float(x),float(z),&f).y; joined = joined && fabsf(y-last)<700.f; last=y; }
        }
        check(joined, "no wall between the last field and the first hill");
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
    check(weather::pools() > 0.f && weather::pools() < 0.7f, "water runs together only on soaked ground, and slowly");
    run(60);
    check(weather::pools() == 1.f, "pools stand after a minute and a half of heavy rain");

    weather::set(weather::Clear);
    run(10);
    check(weather::rain() == 0 && weather::wet() > 0.7f, "the rain stops, the ground is still wet");
    run(100);
    check(weather::wet() == 0, "dry after a minute and a half");
    check(weather::pools() > 0.3f && weather::pools() < 0.8f, "the pools outlast the wet tar");
    run(200);
    check(weather::pools() == 0.f, "and are gone after some four minutes");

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
    check(std::fabs(daylight::sample(weather::light_ticks(5)).hour - 7.f) < 0.05f, "the player's hour holds through a scene");
    weather::set_time(-1);
    run(0.1f);
    check(weather::light_ticks(5) == 90 * 60, "a scene's own hour goes before the town's clock");
    weather::exposure() = -1;
    check(weather::light_ticks(77) == 77, "back to the clock");

    // A lamp stays on its body in the pictures between two ticks.
    {
        weather::Channel road;
        weather::Fleet f;
        f.count = 1;
        f.car[0].item_idx = 7;
        f.car[0].x = 1000.f; f.car[0].z = 5000.f; f.car[0].dx = 0.f; f.car[0].dz = 1.f;
        road.publish(f);
        f.car[0].z = 5110.f; f.car[0].dx = 1.f; f.car[0].dz = 0.f;
        road.publish(f);
        const weather::Fleet half = weather::drawn(road.read(), .5f), last = weather::drawn(road.read(), 1.f);
        check(std::fabs(half.car[0].z - 5055.f) < .01f && std::fabs(last.car[0].z - 5110.f) < .01f, "a lamp is drawn where its body is");
        check(std::fabs(half.car[0].dx - half.car[0].dz) < .001f && std::fabs(std::hypot(half.car[0].dx, half.car[0].dz) - 1.f) < .001f, "and looks the way it does");
        f.car[0].z = 90000.f;
        road.publish(f);
        check(weather::drawn(road.read(), .5f).car[0].z == 90000.f, "one that was put elsewhere does not fly there");
    }

    printf(g_fail ? "FAILED: %d\n" : "ALL PASS\n", g_fail);
    return g_fail ? 1 : 0;
}
