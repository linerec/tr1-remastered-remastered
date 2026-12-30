// The sky over Lara's Home by the hour and the weather (included by rock.cpp after home_night.inl). The air is
// computed on a worker thread (sky_atmo.h), only when the hour or the haze changes, and the picture's finish draws it
// (home_sky_glsl.h): two textures, the air now and at the photographed hour (kSW x 2 kSH, half floats), and the
// photograph's clear sky and clouds (sky_photo.h); fifteen uniforms; and the haze's colour for every program
// (uAtmHaze, home_night.inl's rk_horizon). All on the render thread but the baking.
namespace home_sky {
constexpr int kLutUnit = 25, kPhotoUnit = 26;
struct State {
    bool on = false;   // this frame: Lara's Home with the sky by the hour
    sky::Look look;
    sky::Sky now, then;
    bool have_now = false, have_then = false, up_now = false, up_then = false;
    GLuint lut = 0, photo = 0;
    unsigned long long drawn = 0;   // the last frame the finish drew it (none: the photograph shows, so the haze is it)
    float u[21][4] = {};
    float fog[3] = {.5f, .5f, .5f};      // its colour now (linear), whether there is any or not
    float haze[4] = {1.f, 1.f, 1.f, 0.f};
    float veil[4] = {};                  // in fog every haze has the fog's colour: that, and how far it has come to it
};
State st;
// A program's own haze as it is at this hour and in this weather (home_night.inl's rk_horizon).
void tint(float* c) { for (int i = 0; i < 3; ++i) c[i] = c[i] * st.haze[i] * (1.f - st.veil[3]) + st.veil[i] * st.veil[3]; }
sky::Baker& baker() {   // (never destroyed: its thread may still be baking when the game exits)
    static sky::Baker* b = new sky::Baker;
    return *b;
}

// What stood in the sky that day of 1997 and no other (almanac.h, year.h).
int today() { return year::today(); }
using sky::moon;
// fog_tick: what the sky should be now. home: Lara's Home outdoors is shown; the rest from the town's day and weather.
void tick(bool home, float hour, float rain, float snow, float lamps, float seconds) {
    static int want = 1;
    static ULONGLONG asked = 0;
    const ULONGLONG t = GetTickCount64();
    if (t - asked >= 2000) {   // (the panel or the test channel can turn it off)
        asked = t;
        want = cfg_int(L"weather", L"sky", 1);
    }
    st.on = home && want != 0;
    st.haze[3] = st.veil[3] = 0.f;
    if (!st.on) return;
    st.look.hour = hour;
    st.look.rain = rain;
    st.look.snow = snow;
    st.look.lamps = lamps;
    st.look.seconds = seconds;
    st.look.cloud = weather::cloud();
    const int day = today();
    const float clock = year::hour();                      // the painted sun has hours of its own (year_air.h)
    sky::Moon m;
    float phase[4] = {0.f, 0.f, 0.f, weather::fog()}, shade[4] = {99.f, 0.f, 0.f, 1.f};
    moon(almanac::julian(day, clock), m, phase, shade);
    st.look.moon = m;
    // (the hour to half a minute and the haze to a fiftieth: the worker bakes the latest asked, a few ms each)
    const float ov = (std::max)(sky::overcast(rain, snow), sky::dull(st.look.cloud));
    const bool ours = year::sun_at_noon() > 0.f;
    st.look.clouds = ours ? year::clouds_there(day, clock) : 1.f;
    st.look.which = ours ? static_cast<float>(day % 97) : 0.f;
    st.look.noon = year::sun_at_noon();                    // the winter sun stays low; a scene that holds its hour was lit for the painted one
    baker().want(std::floor(hour * 120.f + .5f) / 120.f, std::floor(sky::haze_of(ov) * 50.f + .5f) / 50.f, m, st.look.noon);
    if (baker().take(st.now)) { st.have_now = true; st.up_now = false; }
    if (!st.have_then && baker().photo(st.then)) { st.have_then = true; st.up_then = false; }
    if (!st.have_now || !st.have_then) return;   // (the first fraction of a second: the photograph as it was)
    sky::uniforms(st.now, st.then, st.look, st.u, st.haze);
    sky::events(day, clock, st.u[4][3], st.u + 15);
    // In the town houses and trees stand before the photograph's far land: its colour in their haze ended in a line at its top.
    const float out = float(*reinterpret_cast<const int32_t*>(g_base + tr1::RVA_CAMERA_POS_X + 8)) / 1024.f - float(city::kZ);
    st.u[9][3] = city::downs::ready() ? 2.f : (std::min)(1.f, (std::max)(0.f, out / 24.f));
    // Over the streets a low cloud is lit from below: in these years with the colour of sodium.
    if (const float lit = ov * lamps * sky::smooth(-.02f, -.15f, sky::elevation(st.now.sun)) * sky::smooth(0.f, 24.f, out); lit > 0.f) {
        const float sodium[3] = {.034f, .021f, .012f};
        for (int i = 0; i < 3; ++i) st.u[10][i] += sodium[i] * lit;
    }
    // Fog: every program's haze takes its colour, and the sky is what one sees through seventy metres of it.
    {
        const float thick = weather::fog(), k = sky::smooth(.0f, .22f, thick), glow = thick * lamps * sky::smooth(-.02f, -.15f, sky::elevation(st.now.sun));
        const sky::V3 c = sky::fog_light(st.now, rain, m);
        // Over the path in the grass there is no street lamp: what lights the fog there is the night itself. // JOY strip
        const float open = strip::mist > 0.f && !strip::evening() ? 1.f - sky::smooth(0.f, 24.f, out) : 0.f;
        const auto lit = [&](float sodium, float grey) { return (sodium + (grey - sodium) * open) * glow; };
        const float own[3] = {c.x + lit(.060f, .070f), c.y + lit(.031f, .089f), c.z + lit(.011f, .113f)};
        for (int i = 0; i < 3; ++i) {
            st.u[20][i] = st.fog[i] = st.veil[i] = own[i];
        }
        st.veil[3] = k;   // (not as a multiple of the game's: that is dark, and what had another one shone)
        const float mine = city_pass::old_fog();           // what is a body of air lays itself over the sky
        st.u[20][3] = mine > .004f ? 3.f * 70.f / year::sees(mine) : 0.f;
        const float left = std::exp(-st.u[20][3] * 1.6f);
        st.u[1][3] *= left;                                // no disc in it, and no glitter
        st.u[3][3] *= left; st.u[4][3] *= left; st.u[15][3] *= left;
        for (int i = 0; i < 3; ++i) { st.u[2][i] *= left; st.u[4][i] *= left; }
    }
    memcpy(st.u[18], phase, sizeof phase);
    memcpy(st.u[19], shade, sizeof shade);
    // Where the moon is not up its disc stays away, whatever lights the clouds.
    if (sky::elevation(sky::from(static_cast<float>(almanac::moon_sight(almanac::julian(day, clock)).az), static_cast<float>(almanac::moon_sight(almanac::julian(day, clock)).el))) < 0.f)
        st.u[3][3] = 0.f;
    // The sea goes by the wind of that hour, or by the rain somebody asked for.
    st.u[7][3] = (std::max)(weather::mode() == weather::kAuto ? 0.f : st.u[7][3], (std::min)(1.f, (std::max)(0.f, (weather::wind() - .10f) * 1.35f)));
    st.haze[3] = frame_id() - st.drawn <= 3 ? 1.f : 0.f;
    if (st.haze[3] < .5f) st.veil[3] = 0.f;
}

// The picture's finish: the textures (made once, the air uploaded when it changed) and the uniforms of its program.
// The new sky draws this frame (the bloom then waits for it: the photograph's sun under it glowed through at night).
bool live() { return st.on && st.have_now && st.have_then; }
void apply(GLuint q, GLint loc_lut, GLint loc_photo, GLint loc_u) {
    float off[4] = {0.f, 0.f, 0.f, 0.f};
    if (loc_u < 0) return;
    if (!st.on || !st.have_now || !st.have_then) { g.ProgramUniform4fv(q, loc_u, 1, off); return; }
    st.drawn = frame_id();
    if (!st.photo)
        with_texture(kPhotoUnit, GL_TEXTURE_2D, st.photo, [&] {
            g.TexImage2D(GL_TEXTURE_2D, 0, static_cast<GLint>(0x8C43 /*GL_SRGB8_ALPHA8*/), sky::kPhotoW, sky::kPhotoH, 0,
                         GL_RGBA, GL_UNSIGNED_BYTE, sky::kPhoto);
        });
    if (!st.up_now || !st.up_then || !st.lut) {
        const bool fresh = st.lut == 0;
        with_texture(kLutUnit, GL_TEXTURE_2D, st.lut, [&] {
            if (fresh)
                g.TexImage2D(GL_TEXTURE_2D, 0, static_cast<GLint>(0x881A /*GL_RGBA16F*/), sky::kSW, 2 * sky::kSH, 0,
                             GL_RGBA, GL_FLOAT, nullptr);
            if (!st.up_now || fresh)
                g.TexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, sky::kSW, sky::kSH, GL_RGBA, GL_FLOAT, st.now.rgba.data());
            if (!st.up_then || fresh)
                g.TexSubImage2D(GL_TEXTURE_2D, 0, 0, sky::kSH, sky::kSW, sky::kSH, GL_RGBA, GL_FLOAT, st.then.rgba.data());
        });
        st.up_now = st.up_then = true;
        if (fresh) {   // (round the sky the azimuth wraps; with_texture clamped it)
            GLint active = 0;
            g.GetIntegerv(GL_ACTIVE_TEXTURE, &active);
            g.ActiveTexture(GL_TEXTURE0 + kLutUnit);
            g.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, static_cast<GLint>(GL_REPEAT));
            g.ActiveTexture(GL_TEXTURE0 + kPhotoUnit);
            g.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, static_cast<GLint>(GL_REPEAT));
            g.ActiveTexture(static_cast<GLenum>(active));
        }
    }
    GLint active = 0;
    g.GetIntegerv(GL_ACTIVE_TEXTURE, &active);
    g.ActiveTexture(GL_TEXTURE0 + kLutUnit);
    g.BindTexture(GL_TEXTURE_2D, st.lut);
    g.ActiveTexture(GL_TEXTURE0 + kPhotoUnit);
    g.BindTexture(GL_TEXTURE_2D, st.photo);
    g.ActiveTexture(static_cast<GLenum>(active));
    const GLint ul = kLutUnit, up = kPhotoUnit;
    if (loc_lut >= 0) g.ProgramUniform1iv(q, loc_lut, 1, &ul);
    if (loc_photo >= 0) g.ProgramUniform1iv(q, loc_photo, 1, &up);
    g.ProgramUniform4fv(q, loc_u, 21, st.u[0]);
}
// Another program's view of the same air and clouds (the sea mirrors the sky: home_ocean.inl), as apply() left them.
void bind(GLuint q, GLint loc_lut, GLint loc_photo, GLint loc_u) {
    if (!st.lut || !st.photo || loc_u < 0) return;
    GLint active = 0;
    g.GetIntegerv(GL_ACTIVE_TEXTURE, &active);
    g.ActiveTexture(GL_TEXTURE0 + kLutUnit);
    g.BindTexture(GL_TEXTURE_2D, st.lut);
    g.ActiveTexture(GL_TEXTURE0 + kPhotoUnit);
    g.BindTexture(GL_TEXTURE_2D, st.photo);
    g.ActiveTexture(static_cast<GLenum>(active));
    const GLint ul = kLutUnit, up = kPhotoUnit;
    if (loc_lut >= 0) g.ProgramUniform1iv(q, loc_lut, 1, &ul);
    if (loc_photo >= 0) g.ProgramUniform1iv(q, loc_photo, 1, &up);
    g.ProgramUniform4fv(q, loc_u, 21, st.u[0]);
}
}
