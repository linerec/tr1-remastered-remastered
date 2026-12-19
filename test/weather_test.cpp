// Offline test for weather.h: the player's weather and hour over the town's forecast and clock.
#include <cstdio>
#include <cmath>

#include "../src/weather.h"

using namespace trmod;

static int g_fail = 0;
static void check(bool ok, const char* what) {
    printf("  [%s] %s\n", ok ? "PASS" : "FAIL", what);
    if (!ok) ++g_fail;
}
static void run(float seconds) { for (float t = 0; t < seconds; t += 0.05f) weather::tick(0.05f); }

int main() {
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
