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
    float u[15][4] = {};
    float haze[4] = {1.f, 1.f, 1.f, 0.f};
};
State st;
sky::Baker& baker() {   // (never destroyed: its thread may still be baking when the game exits)
    static sky::Baker* b = new sky::Baker;
    return *b;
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
    // (the hour to half a minute and the haze to a fiftieth: the worker bakes the latest asked, a few ms each)
    const float ov = sky::overcast(rain, snow);
    baker().want(std::floor(hour * 120.f + .5f) / 120.f, std::floor(sky::haze_of(ov) * 50.f + .5f) / 50.f);
    if (baker().take(st.now)) { st.have_now = true; st.up_now = false; }
    if (!st.have_then && baker().photo(st.then)) { st.have_then = true; st.up_then = false; }
    if (!st.have_now || !st.have_then) return;   // (the first fraction of a second: the photograph as it was)
    sky::uniforms(st.now, st.then, st.look, st.u, st.haze);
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
    g.ProgramUniform4fv(q, loc_u, 15, st.u[0]);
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
    g.ProgramUniform4fv(q, loc_u, 15, st.u[0]);
}
}
