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
};
State st;
sky::Baker& baker() {   // (never destroyed: its thread may still be baking when the game exits)
    static sky::Baker* b = new sky::Baker;
    return *b;
}

// What stood in the sky that day of 1997 and no other (almanac.h, year.h).
int today() { return year::today(); }
// The moon where it stood, as bright as it was lit; and the earth's shadow, when it went through it.
void moon(double jd, sky::Moon& m, float* phase, float* shade) {
    const auto at = [](const almanac::Sight& s) { return sky::from(static_cast<float>(s.az), static_cast<float>(s.el)); };
    const auto p = almanac::moon(jd);
    const sky::V3 real = at(almanac::look(p, jd)), sun = at(almanac::look(almanac::sun(jd), jd));
    m.real = true;
    m.dir = at(almanac::moon_sight(jd));
    phase[0] = sun.x; phase[1] = sun.y; phase[2] = sun.z;
    const auto e = almanac::eclipse(jd);
    const float r = static_cast<float>(std::asin(.2725 / p.dist));
    const sky::V3 off = (sun * -1.f - real) * (1.f / r);
    const bool near_ = e.off < 9.;
    shade[0] = near_ ? off.x : 99.f; shade[1] = near_ ? off.y : 0.f; shade[2] = near_ ? off.z : 0.f;
    shade[3] = near_ ? static_cast<float>(e.shadow) : 1.f;
    const float lit = static_cast<float>(almanac::moon_lit(jd)), dark = near_ ? (std::min)(1.f, (std::max)(0.f, static_cast<float>(e.shadow + 1. - e.off) * .5f)) : 0.f;
    m.light = std::pow(lit, 1.7f) * (1.f - .97f * dark) * sky::smooth(-.02f, .10f, sky::elevation(m.dir));
    // Without it there is the light of the stars and the town's own.
    if (m.light < .05f) { m.light = .05f; m.dir = sky::elevation(m.dir) > .02f ? m.dir : sky::V3{0.f, -1.f, 0.f}; }
}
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
    st.haze[3] = 0.f;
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
    // Fog: every program's haze takes its colour, and the sky is what one sees through seventy metres of it.
    {
        const float thick = weather::fog(), k = sky::smooth(.0f, .22f, thick), glow = thick * lamps * sky::smooth(-.02f, -.15f, sky::elevation(st.now.sun));
        const sky::V3 c = sky::fog_light(st.now, rain, m);
        const float* const game = game_fog();
        const float own[3] = {c.x + .060f * glow, c.y + .031f * glow, c.z + .011f * glow};
        for (int i = 0; i < 3; ++i) {
            st.u[20][i] = st.fog[i] = own[i];
            if (game && game[i] > 1e-5f) st.haze[i] += (own[i] / game[i] - st.haze[i]) * k;
        }
        st.u[20][3] = thick > .004f ? 3.f * 70.f / year::sees(thick) : 0.f;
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
