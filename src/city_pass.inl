// Kingsmere in the game's frame (included by rock.cpp). city_gl.cpp draws; this hands it the camera, the hour and the
// air, all as the rooms have them, so the ridge and the city stand in one light.
namespace city_pass {
struct State {
    unsigned level = 0;
    bool tried = false;
    unsigned long long drawn = kNever, told = 0;
};
State s;

void* gl_proc(const char* name) {
    static auto wgl = reinterpret_cast<PROC(WINAPI*)(LPCSTR)>(GetProcAddress(GetModuleHandleW(L"opengl32.dll"), "wglGetProcAddress"));
    PROC p = wgl ? wgl(name) : nullptr;
    const auto n = reinterpret_cast<intptr_t>(p);
    if (n >= -1 && n <= 3) p = GetProcAddress(GetModuleHandleW(L"opengl32.dll"), name);
    return reinterpret_cast<void*>(p);
}
bool near_() { return city::ready() && g_level.ok && g_level.number == 0 && city::near_city(g_fx.view[3], g_fx.view[11], film_home::town_reach()); }
void shut() { mist::close(); /* JOY mist */ country::life_close(); country::join_close(); yearshow::close(); city::rooms_close(); machines::close(); city::people_close(); city::shut(); city::close(); }
// Once a picture at the title. The first time after an update the driver needs seconds for the city's programs, and they were all made in the
// first picture of Lara's Home: 11 s without a sign of life. How many are not done yet.
int title() {
    static bool done = false;
    if (done) return 0;
    if (GetFileAttributesW((std::wstring(module_dir()) + L"\\trr_city\\city.trc").c_str()) == INVALID_FILE_ATTRIBUTES) { done = true; return 0; }
    // One program a picture, by turns, so that the title goes on moving. A driver that makes them while we wait gets no more either.
    static int (*const make[])(city::Loader) = {&city::ahead, &city::people_ahead, &roomgl::ahead, &machgl::ahead, &yeargl::ahead, &country::join_ahead, &filmplay::ahead, &filmstage::ahead};
    static int of[] = {1, 1, 1, 1, 1, 1, 1, 1}, turn = 0;
    if (g_parallel) city::side_by_side_already();
    for (int k = 0; k < 8; ++k) {
        const int i = (turn + k) % 8;
        if (!of[i]) continue;
        of[i] = make[i](&gl_proc);
        turn = i + 1;
        break;
    }
    int left = 0;
    for (int n : of) left += n;
    done = !left;
    return left;
}
// Fog in the town is a body of air (city_fog.inl). In the manor's country, under ground, in a house and in a film it is what it was, a colour with
// the distance; between the two, over some fifty yards of the road, the one goes as the other comes. How much is the town's:
float vapour_share() {
    static unsigned long long at = kNever;
    static float share = 0;
    const auto frame = frame_id();
    if (frame == at) return share;
    at = frame;
    share = 0;
    if (!g_level.ok || g_level.number != 0 || !city::ready() || !city::fog_able() || filmplay::live() || images::peeking()) return share;
    const float x = g_fx.view[3], z = g_fx.view[11] / 1024.f - float(city::kZ);
    if (strip::evening()) return share = strip::bank; // JOY strip
    if (z <= 0.f || !city::near_city(x, g_fx.view[11], film_home::town_reach()) || city::sunk(x, g_fx.view[7], g_fx.view[11])) return share;
    const float t = (std::min)(1.f, z / 20.f);
    return share = t * t * (3 - 2 * t);
}
// What is left of the old one for everybody who asks how far one sees.
float old_fog() { return weather::fog() * std::pow(1.f - vapour_share(), .4545f); }
struct { unsigned long long frame = kNever; city::View v; } fogged_;
unsigned long long boatFrame=kNever; // JOY boat, vapour consumes the fog stamp
// The fog's light and distances for the finish of this picture; lay: over it at once.
bool vapour(bool lay, unsigned out[2]) {
    if (fogged_.frame != frame_id() || !fogged_.v.vapour.on) return false;
    fogged_.frame = kNever;
    return city::fog_draw(fogged_.v, lay, out);
}
// With the level, while its picture is still dark: reading takes about half a second.
void open() {
    if (s.level == g_land_level && s.tried) return;
    s.level = g_land_level;
    s.tried = true;
    const size_t rooms = g_level.fog_rooms.size();
    const bool here = g_level.ok && g_level.number == 0 && rooms == ::tr1::HOME_ROOMS;
    if (g_level.ok && g_level.number == 0 && !here && rooms > 180) {       // ours, but of another build than this DLL: say so
        char why[80];
        sprintf_s(why, "GYM.PHD has %zu rooms, this version wants %d", rooms, ::tr1::HOME_ROOMS);
        shortage::leave(shortage::City, shortage::BadFile, why);
    }
    if (!here) { shut(); city::shut_off(false); if (g_level.number == 0 && shortage::out(shortage::Shapes)) shortage::leave(shortage::City, shortage::NoMemory, "nor its ground"); return; }
    if (city::ready()) return;
    // Each part by itself: what cannot be had is given back and left out, with one line in the log and a word to the player. The
    // megabytes are what trr.log said of the part ("memory: ..."), the driver's share with it.
    mem_note("before the city");
    s.tried = false;                           // (no memory for so little as this path: then the next picture asks again)
    std::string why;
    const std::wstring folder = std::wstring(module_dir()) + L"\\trr_city";
    s.tried = true;
    const auto part = [&](shortage::What what, size_t megabytes, auto open_, auto close_) {
        why.clear();
        if (shortage::open(what, megabytes, open_, close_)) return true;
        const bool card = why.find("OpenGL") != std::string::npos || why.find("storage blocks") != std::string::npos || why == "shaders";
        if (!shortage::out(what)) shortage::leave(what, card ? shortage::Card : shortage::BadFile, why.c_str());
        return false;
    };
    city::swash_mode(tier_now() < 2 && cfg_int(L"weather", L"swash", 1) == 1 ? 2 : cfg_int(L"weather", L"swash", 1),home_night::light.hour,ocean::storm_share(),
                     -weather::wind()*weather::state().from_z); // JOY swash
    const bool there = part(shortage::City, 560, [&] { return city::open(folder.c_str(), &gl_proc, why); }, [] { city::close(); });
    city::shut_off(!there);
    if (!there) return;                        // the road ends at its edge then; the player is told why (shortage_say.h)
    city::place(city::kX * 1024.f, 2560.f, city::kZ * 1024.f);
    mem_note("the city");
    part(shortage::Machines, 20, [&] { return machines::open(&gl_proc, why); }, [] { machines::close(); });
    mem_note("machines");
    part(shortage::Folk, 330, [&] { return city::people_open(folder.c_str(), &gl_proc, why); }, [] { city::people_close(); });
    mem_note("its people");
    part(shortage::Rooms, 130, [&] { return city::rooms_open(folder.c_str(), &gl_proc, why); }, [] { city::rooms_close(); });
    mem_note("its rooms");
    part(shortage::Year, 190, [&] { return yearshow::open(&gl_proc, why); }, [] { yearshow::close(); });
    mem_note("the year");
    yearshow::ears = [](const char* sound, const float at[3], float gain) { citysound::play(sound, at, gain); };
    yearshow::extras = [](yearshow::Extra* out, int room) {
        static_assert(sizeof(yearshow::Extra) == sizeof(mindplay::Out), "one as the other");
        return mindplay::out_there(reinterpret_cast<mindplay::Out*>(out), room);
    };
}
struct { unsigned long long frame = ~0ull; float clear = 0, reach = 0; } g_town;
float town_clear(unsigned long long now) { return g_town.frame <= now && now - g_town.frame <= 1 ? g_town.clear : 0.f; }
float town_reach(unsigned long long now) { return town_clear(now) != 0.f ? g_town.reach : 0.f; }     // where its shaders let it end
// She is out in the streets; stands: and this picture's town is still to come, draw(). (The sea asks from within draw().)
bool streets(unsigned long long frame) {
    return g_cam_frame == frame && g_level.ok && g_level.number == 0 && !images::peeking() && city::ready() && g_fx.view[11] > city::kZ * 1024.f;
}
bool stands(unsigned long long frame) { return s.drawn != frame && streets(frame); }
void draw() {
    const auto frame = frame_id();
    if (s.drawn == frame || g_cam_frame != frame || !g_level.ok || g_level.number != 0 || images::peeking()) return;
    s.drawn = frame;
    open();
    if (city::ready() && shortage::out(shortage::City)) {                    // the control thread could not have its walls (city_game.cpp)
        shut();
        if (g_fx.view[11] < (city::kZ - 8) * 1024.f) city::shut_off(true);   // not if she is in it: she would stand in the wall
    }
    city::View v;
    memcpy(v.rows, g_fx.view, sizeof v.rows);
    const bool there = v.rows[11] > city::kZ * 1024.f;   // out in its streets, or in its river
    if (!city::ready()) return;
    memcpy(v.proj, g_cam_proj, sizeof v.proj);
    v.behind = &ocean::behind;
    v.swell = ocean::storm_share(); // JOY swash
    // From the manor, and from within a house, nothing of the town is seen; but a car of hers may stand there.
    v.only = (g_far_in > .98f && !there) || !city::near_city(v.rows[3], v.rows[11], film_home::town_reach());
    // The entrance of the caves on the hill stands in the same renderer. The town is drawn from there only while a film plays in the live
    // level, whose lens sees further (film_home::town_reach): then all three lie in one picture, the town, the gate, and what the film brings.
    const bool gate = home_gate::in_sight(v.rows[3], v.rows[7], v.rows[11], g_far_in > .98f && !there);
    const bool hers = v.only && city::cars_near(v.rows[3], v.rows[11], 110.f), film = filmplay::live();
    if (v.only && !hers && !gate && !film && !city::downs::ready()) return;
    GLint vp[4] = {};
    g.GetIntegerv(0x0BA2 /*GL_VIEWPORT*/, vp);
    v.width = vp[2];
    v.height = vp[3];
    v.seconds = fog_seconds();
    const auto& sun = home_night::light;
    v.night = sun.night; v.amber = sun.amber; v.lamps = sun.lamps; v.hour = sun.hour;
    v.day = home_sky::today();
    v.cloud = weather::cloud(); v.fog = weather::fog(); v.wind = weather::wind();
    v.from[0] = weather::state().from_x; v.from[1] = weather::state().from_z;
    // The haze colour the finish takes off again before it paints the sky's own (home_distance.inl).
    const float hue[] = {1.f - .955f * sun.night + .20f * sun.amber, 1.f - .925f * sun.night + .044f * sun.amber, 1.f - .85f * sun.night - .012f * sun.amber};
    const auto& atm = home_sky::st.haze;
    for (int i = 0; i < 3; ++i) v.mist[i] = g_sky.fog[i] * (atm[3] > .5f ? 1.f : hue[i]);
    if (atm[3] > .5f) home_sky::tint(v.mist);
    v.mist[3] = 1.f;
    v.clear = (std::max)(g_far_real[0], 420.f * 1024.f);   // a city shows further than a hedge
    v.clear = (std::min)(v.clear, year::sees(old_fog()) * 434.f / 3.f);        // but not in this
    memcpy(v.haze, home_sky::st.fog, sizeof home_sky::st.fog);
    v.haze[3] = weather::low();
    v.fret = weather::fret();
    if (const float at_ = seashow::clock(); at_ >= 0) {       // the giant in the fog (sea_show.h)
        const auto from = seashow::place();
        v.visit.on = true; v.visit.t = at_; v.visit.x = from.x * 434; v.visit.z = from.z * 434; v.visit.out = from.out; v.visit.course = from.course;
    }
    if (const float share = vapour_share(); share > 0.f) {
        v.vapour.on = true;
        v.vapour.thick = weather::fog_all() * std::pow(share, .4545f);
        v.vapour.top = weather::fog_top();
        v.vapour.creep = weather::creep() * share;
        if(strip::evening()) strip::sea_bank(v,share); // JOY strip
    }
    v.reach = city::kFar;
    ocean::lens(frame);
    const bool wet = murk::on && murk::lens.under > -.19f;                       // the sea's edge is known to a hand's breadth
    if (there && (wet ? murk::lens.in : city::sunk(v.rows[3], v.rows[7], v.rows[11]))) {
        const float day = 1.f - .94f * sun.night, own = murk::on && murk::lens.in ? murk::lens.share : 0.f;      // (what the finish lays over it: murk.h)
        v.under = true;
        v.mist[0] = .030f * day; v.mist[1] = .082f * day; v.mist[2] = .070f * day;
        v.clear = 3.6f * 1024.f * std::pow(420.f / 3.6f, own);
        v.vapour.on = false;
        v.reach = (22.f + 44.f * own) * 1024.f;
    }
    g_town = {frame, there && g_far_in < .02f ? v.clear : -v.clear, v.reach};
    if (v.vapour.on && g_town.clear > 0 && !v.only && !v.visit.on && !strip::flying && !(g_cut & 32768) && home_sky::live() && home_sky::st.lut) // JOY mist
        mist::prepare(frame, gl_proc, module_dir(), (5120.f - v.rows[7]) / 434.f, v.vapour.thick, v.vapour.top, v.vapour.creep, v.haze[3], v.fret);
    const auto& time = home_night::frame;
    v.rain = time.rain.rate; v.wet = time.rain.wet; v.snow = weather::street_cover(time.cover);
    v.quality = tier_now();
    v.give = g_governor.step;
    v.whole = g_city_whole;
    static bool light = cfg_int(L"city", L"light", 1) != 0;
    if (cfg_testing() && frame % 60 == 0) light = cfg_int(L"city", L"light", 1) != 0;
    v.bounce = light;
    v.graded = g_post.grade;
    if (v.only) {
        city::downs::alone(v);
        v.reach = 160.f * 1024.f;
        card::part(card::Loose);
        if (hers) { city::draw_hers(); city::draw(v); }
        if (gate) {
            city::View w = v;
            w.only = false;
            w.reach = city::kFar;                            // the summit over it is seen from the whole country
            home_gate::draw(w, &gl_proc);
        }
        if (film) { v.only = false; v.reach = city::kFar; filmplay::picture(v); }
        card::part(card::None);
        if (cfg_testing() && frame - s.told > 600) {
            s.told = frame;
            if (hers) log("city: her cars alone, %.2f ms on the card", city::stats().gpu_ms);
            if (gate) log("home_gate: %.2f ms on the card", home_gate::milliseconds());
        }
        return;
    }
    // One night of the year, at eighteen minutes past two, the liner's lights go out, and come back with the morning.
    static bool lit = true;
    const bool now = v.day != 104 || !((v.hour >= 2.283f && v.hour < 2.292f) || (v.hour >= 2.3f && v.hour < 6.f));
    if (now != lit) { lit = now; city::ship(true, lit); }
    // The card NO SAILING TODAY on the supply board (booths.py) is taken away while the boat goes.
    static int card = -2;
    static bool gone = false;
    if (card == -2) {
        card = -1;
        const int kind = city::prop("supply_card");
        city::Moving m;
        for (unsigned i = 0; kind >= 0 && card < 0 && city::thing(i, m); ++i) if (int(m.mesh) == kind) card = int(i);
    }
    if (card >= 0 && gone != supply_boat()) { gone = !gone; city::hide(unsigned(card), gone); }
    static std::vector<city::GuestLamp> lent;
    lent.clear();
    city::story_lamps(lent);
    yearshow::firelight(v,lent);
    nights::lights(lent); // JOY night
    static std::vector<city::GuestLamp> aloft;
    aloft.clear();
    { const float eye[3] = {v.rows[3], v.rows[7], v.rows[11]}; rope::lights(aloft, lent, eye); beacon::lights(aloft,eye); } // JOY beacon
    city::guest_lamps(v, lent.data(), lent.size());
    city::air_lamps(v, aloft.data(), aloft.size());
    city::light_her(v);
    town_actor::ground(v);
    const auto tv = yearshow::telly(v.day, v.hour, v.seconds);
    memcpy(v.telly, tv.light, sizeof v.telly);
    v.dim = tv.dim;
    city::nods_air({v.day, v.hour, v.wet, v.rain, v.snow});
    card::part(card::Loose);
    city::draw_loose(v);
    city::rooms_draw(v);
    city::draw(v);
    card::part(card::Loose);
    mindplay::eye(v, (std::min)(1.f, (std::max)(0.f, float(*reinterpret_cast<const int32_t*>(g_base + tr1::RVA_FRAME_FRAC)) / 256.f)));
    card::part(card::Country);
    country::join_draw(v, &gl_proc);
    card::part(card::Glass);
    city::rooms_glass(v);
    card::part(card::Year);
    yearshow::draw(v);
    card::part(card::Machines);
    machines::draw(v);
    if (gate) {                                              // a film on the hill has the town in sight, too
        city::View w = v;
        w.reach = city::kFar;
        home_gate::draw(w, &gl_proc);
    }
    if (film) filmplay::picture(v);
    fogged_.v = v; fogged_.frame = frame;
    boatFrame=frame; // JOY boat
    card::part(card::None);
    if (cfg_testing() && frame - s.told > 600) {
        s.told = frame;
        const auto c = city::stats();
        if (gate) log("home_gate: %.2f ms on the card", home_gate::milliseconds());
        if (city::people_there()) {
            const auto p = city::people_count();
            log("city: people %.2f ms on the card, %u pieces, %.2f M triangles", p.gpu_ms, p.instances, p.triangles / 1e6);
        }
        log("year: %s", yearshow::story().c_str());
        log("city: %.2f ms on the card, %u chunks in view, clear %.0f, reach %.0f; fog %.2f to %.0f m, %.0f C, damp %.0f%%", c.gpu_ms, c.chunks, v.clear, v.reach, v.vapour.on ? v.vapour.thick : 0.f, v.vapour.top,
            weather::state().warm.load(), weather::state().damp.load() * 100.f);
    }
}
// Words over the finished picture: what the action key does in a room, the paper she holds.
void overlay(HDC dc, bool filmFinished) {
    if (filmplay::sheet()) {                                 // a film is just over: its last colour, before there is a level and over its first pictures
        RECT all = {};
        const HWND own = WindowFromDC(dc);
        static const auto to = reinterpret_cast<void(APIENTRY*)(GLenum, GLuint)>(gl_proc("glBindFramebuffer"));
        if (own && to && GetClientRect(own, &all) && all.right > 0 && all.bottom > 0) {
            GLint had = 0;
            g.GetIntegerv(0x8CA6, &had);
            if (had) to(0x8CA9, 0);
            filmplay::lift(int(all.right), int(all.bottom), g_level.ok && game_in_level());
            if (had) to(0x8CA9, GLuint(had));
        }
    }
    if (!g_level.ok || g_level.number != 0) return;
    RECT rc = {};
    const HWND w = WindowFromDC(dc);
    if (!w || !GetClientRect(w, &rc) || rc.right <= 0 || rc.bottom <= 0) return;
    static const auto bind = reinterpret_cast<void(APIENTRY*)(GLenum, GLuint)>(gl_proc("glBindFramebuffer"));
    GLint was = 0;
    g.GetIntegerv(0x8CA6, &was);
    if (was && bind) bind(0x8CA9, 0);
    if (!filmFinished) {   // no sheet on this driver, or no live film
        filmplay::colours(int(rc.right), int(rc.bottom));
        filmplay::overlay(int(rc.right), int(rc.bottom));
    }
    if (s.drawn != kNever && frame_id() - s.drawn <= 2) city::rooms_overlay(int(rc.right), int(rc.bottom));
    if (game_in_level() && !menu_is_open() && !map_is_open() && !filmFinished) city::climb::overlay(int(rc.right),int(rc.bottom));
    if (game_in_level() && !menu_is_open() && !map_is_open()) post::overlay(int(rc.right), int(rc.bottom));      // a letter she reads in the hall
    if (was && bind) bind(0x8CA9, GLuint(was));
}
} // namespace city_pass
