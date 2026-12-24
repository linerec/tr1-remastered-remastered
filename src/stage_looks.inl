// What this file works out for a level (its lattice, air, relief maps, water map), kept for every stage that lies in
// memory (stage_images.h) and made ahead for the ones she can walk into: the picture must not stand still when she
// does. Included from rock.cpp.
//
// The live stage's things are where they always were (g_level, g_lat_tex ...). A StageLook is a second set of the same;
// changing over exchanges the two and binds the other textures. Render thread, but for the making (one thread).
struct StageLook {
    Level level;
    GLuint tex[9] = {};
    bool fog_air = false, relief_ready = false;
    float layer_relief[kLayers] = {};
    WaterMap water;
    float water_o[4] = {0, 0, 0, 0};
    Ground ground;
    unsigned land = 0;
    std::atomic<bool> made{false};          // the thread is done with it (its relief maps come later: relief_poll)
    int step = 0;                           // next to go to the card (kLookSteps: all is there)
    int plane = 0;                          // and how much of it is there
};
constexpr int kLookSteps = 6;
constexpr struct { int unit; GLenum target; } k_look_units[9] = {
    {kLatUnit, GL_TEXTURE_3D},       {kSnowLatUnit, GL_TEXTURE_3D}, {kSkyTopUnit, GL_TEXTURE_2D},
    {kFleshUnit, GL_TEXTURE_3D},     {kReliefUnit, GL_TEXTURE_2D_ARRAY_}, {kFogUnit, GL_TEXTURE_3D},
    {kFogAirUnit, GL_TEXTURE_3D},    {-1, GL_TEXTURE_2D},           {kWaterUnit, GL_TEXTURE_2D},
};
GLuint* look_tex(int i) {
    GLuint* const t[9] = {&g_lat_tex, &g_snow_lat_tex, &g_sky_top_tex, &g_flesh_tex, &g_relief_tex,
                          &g_fog_tex, &g_fog_air_tex, &g_speck_floor_tex, &g_water_tex};
    return t[i];
}
std::map<int, std::shared_ptr<StageLook>> g_looks;   // by level; not the live one
uint32_t g_looks_want = 0;                      // the ones asked for before their stages lie in memory (bits)
std::mutex g_looks_mx;                          // what the making threads have to do: looks first, then relief maps
struct LookRelief { std::vector<ReliefJob> todo; int level; };
std::deque<std::shared_ptr<StageLook>> g_looks_todo;
std::deque<LookRelief> g_looks_relief;
int g_looks_threads = 0;
bool g_looks_reliefs = false;                   // one of them makes relief maps: that has time, and two threads of its own
constexpr int kLookThreads = 3;

void look_exchange(StageLook& l) {
    std::swap(g_level, l.level);
    for (int i = 0; i < 9; ++i) std::swap(*look_tex(i), l.tex[i]);
    std::swap(g_fog_air, l.fog_air);
    std::swap(g_relief_ready, l.relief_ready);
    std::swap(g_layer_relief, l.layer_relief);
    std::swap(g_land_level, l.land);
    {
        std::lock_guard<std::mutex> lock(g_water_mx);
        std::swap(g_water, l.water);
        std::swap(g_water_o, l.water_o);
    }
    std::lock_guard<std::mutex> lock(g_def_mx);
    std::swap(g_ground, l.ground);
}
void look_bind() {
    GLint active = 0;
    g.GetIntegerv(GL_ACTIVE_TEXTURE, &active);
    for (int i = 0; i < 9; ++i)
        if (k_look_units[i].unit >= 0) {
            g.ActiveTexture(GL_TEXTURE0 + k_look_units[i].unit);
            g.BindTexture(k_look_units[i].target, *look_tex(i));
        }
    g.ActiveTexture(static_cast<GLenum>(active));
}
void look_ground(const Level& L, Ground& to) {
    to.level = L.number;
    to.x0 = L.x0; to.y0 = L.y0; to.z0 = L.z0;
    to.nx = L.nx; to.ny = L.ny; to.nz = L.nz;
    to.has_snow = L.has_snow;
    to.has_sand = L.has_sand;
    if (L.ok && (L.has_snow || L.has_sand)) to.m = L.snow;
    else to.m.clear();
}

void look_upload(Level& L, StageLook& l, size_t most);

// The live level's things aside, those of `level` in their place, if they are made. False: the caller loads them (the
// statics are then empty, their textures new).
bool look_change(int level) {
    const bool from_two = g_shown_level >= eng::TWO_LEVELS;
    if (level >= eng::TWO_LEVELS) g_shown_walk = false;                    // (nor there)
    if (g_level.number > -1000) {
        auto old = std::make_shared<StageLook>();
        old->made = true;
        old->step = kLookSteps;
        const int n = g_level.number;
        look_exchange(*old);
        g_looks[n] = std::move(old);
    }
    for (auto it = g_looks.begin(); it != g_looks.end();) {                 // stages that are gone
        // (images::here(): the live stage while another game is played inside it, stage_two.inl)
        const bool wanted = it->first >= 0 && it->first < 32 && g_looks_want >> it->first & 1;
        if (it->first == level || it->first == images::here() || images::resident(it->first) || wanted || !it->second->made) {
            ++it;
            continue;
        }
        for (GLuint t : it->second->tex)
            if (t) wide::delete_textures(1, &t);
        it = g_looks.erase(it);
    }
    const auto it = g_looks.find(level);
    bool have = it != g_looks.end() && it->second->made && it->second->level.ok;
    if (have) {
        StageLook& l = *it->second;
        const bool half = l.step < kLookSteps;
        look_exchange(l);
        g_shown_walk = !from_two;               // (home from the other game: at once, she did not walk)
        if (half) log("rock: level %d: %d of %d parts were on the card in time", level, l.step, kLookSteps);
        while (l.step < kLookSteps) look_upload(g_level, l, SIZE_MAX);
        g_looks.erase(it);
        ++g_params_gen;
    } else if (it != g_looks.end()) {
        g_looks.erase(it);
    }
    look_bind();
    return have;
}

// `most` bytes of `l` (its Level in the statics' place: L) to the card: Home's shapes and mist are 250 MB.
void look_upload(Level& L, StageLook& l, size_t most) {
    const auto planes = [&](int unit, GLuint& tex, GLint kind, GLenum format, int bytes, int ny, const std::vector<uint8_t>& data) {
        const size_t one = static_cast<size_t>(L.nx) * ny * bytes;
        if (!one || data.size() < one * L.nz) return true;
        with_texture(unit, GL_TEXTURE_3D, tex, [&] {
            if (!l.plane) g.TexImage3D(GL_TEXTURE_3D, 0, kind, L.nx, ny, L.nz, 0, format, GL_UNSIGNED_BYTE, nullptr);
            const int n = static_cast<int>((std::min)(static_cast<size_t>(L.nz - l.plane), (std::max)(size_t(1), most / one)));
            g.TexSubImage3D(GL_TEXTURE_3D, 0, 0, 0, l.plane, L.nx, ny, n, format, GL_UNSIGNED_BYTE, data.data() + one * l.plane);
            l.plane += n;
        });
        return l.plane >= L.nz;
    };
    bool done = true;
    switch (l.step) {
        case 0: done = planes(kLatUnit, g_lat_tex, static_cast<GLint>(GL_RGBA8), GL_RGBA, 4, L.ny, L.weight); break;
        case 1: done = planes(kSnowLatUnit, g_snow_lat_tex, static_cast<GLint>(GL_RGBA8), GL_RGBA, 4, L.ny, L.snow); break;
        case 2:
            if (!L.weight.empty()) upload_tops(L);
            spare_shapes(L);
            break;
        case 3: done = planes(kFogUnit, g_fog_tex, static_cast<GLint>(GL_RGBA8), GL_RGBA, 4, L.fny, L.fog); break;
        case 4: {
            GLint combined = 0;
            g.GetIntegerv(0x8B4D /*GL_MAX_COMBINED_TEXTURE_IMAGE_UNITS*/, &combined);
            g_fog_air = false;
            if (L.fog.empty()) break;
            const bool have = L.air.size() == static_cast<size_t>(L.nx) * L.fny * L.nz && combined > kFogAirUnit;
            if (have) done = planes(kFogAirUnit, g_fog_air_tex, static_cast<GLint>(GL_R8), GL_RED, 1, L.fny, L.air);
            if (!done) break;
            g_fog_air = have;
            upload_specks(L);
            spare_mist(L);
            break;
        }
        default: look_ground(L, g_ground);
    }
    if (!done) return;
    ++l.step;
    l.plane = 0;
}

void look_make(StageLook& l, int level) {
    LARGE_INTEGER fq, t0, t1;
    QueryPerformanceFrequency(&fq);
    QueryPerformanceCounter(&t0);
    load_level(level, l.level);
    LookRelief relief{{}, level};
    if (l.level.ok) {
        weigh_corners(l.level);
        build_fog_volume(l.level);
        cache_snow_cells(l.level);
        relief.todo = relief_todo(l.level);
    }
    QueryPerformanceCounter(&t1);
    log("rock: level %d made ready ahead, %.0f ms on a thread", level, 1000.0 * (t1.QuadPart - t0.QuadPart) / fq.QuadPart);
    if (!relief.todo.empty()) {
        std::lock_guard<std::mutex> lock(g_looks_mx);
        g_looks_relief.push_back(std::move(relief));
    }
    l.made = true;                          // (from here on it is the render thread's; nothing after this may throw)
}

// Render thread, once a frame: a part of a made one to the card.
void looks_tick() {
    if (g_looks.empty() || images::peeking()) return;
    for (auto& [level, l] : g_looks) {
        if (!l->made || l->step >= kLookSteps || !l->level.ok) continue;
        look_exchange(*l);
        look_upload(g_level, *l, kPortion);
        look_exchange(*l);
        look_bind();
        ++g_params_gen;
        return;
    }
}

// Another stage's things in place while it is looked at through the hall, and back (images::peek). Her stage has been
// drawn already then: what is worked out once a frame (the fog's volume, the specks) is hers.
std::shared_ptr<StageLook> g_look_peeked;
bool look_ready(int level) {
    const auto it = g_looks.find(level);
    return it != g_looks.end() && it->second->made && it->second->step >= kLookSteps && it->second->level.ok;
}
// It could not be made (no memory, no file). She goes over all the same (else she would stand in that hall for ever), and what can
// be had is read then.
bool look_given_up(int level) {
    const auto it = g_looks.find(level);
    return it != g_looks.end() && it->second->made && !it->second->level.ok;
}
void look_peek(int level, bool on) {
    if (on) {
        const auto it = g_looks.find(level);
        if (it == g_looks.end() || g_look_peeked) return;
        g_look_peeked = it->second;
    } else if (!g_look_peeked) {
        return;
    }
    look_exchange(*g_look_peeked);
    look_bind();
    ++g_params_gen;
    ++g_look_epoch;
    if (!on) g_look_peeked.reset();
}

// Relief maps that were made for a level that is not hers just now.
void look_relief(const std::shared_ptr<ReliefSet>& set, GLuint tex) {
    const auto it = g_looks.find(set->level);
    if (it == g_looks.end() || !it->second->made) {
        wide::delete_textures(1, &tex);
        return;
    }
    look_exchange(*it->second);
    relief_take(set, tex);
    look_exchange(*it->second);
}

void looks_work() {
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_BELOW_NORMAL);
    for (;;) {
        std::shared_ptr<StageLook> look;
        LookRelief relief{{}, -1};
        {
            std::lock_guard<std::mutex> lock(g_looks_mx);
            if (!g_looks_todo.empty()) {
                look = g_looks_todo.front();
                g_looks_todo.pop_front();
            } else if (!g_looks_relief.empty() && !g_looks_reliefs) {
                g_looks_reliefs = true;
                relief = std::move(g_looks_relief.front());
                g_looks_relief.pop_front();
            } else {
                --g_looks_threads;
                return;
            }
        }
        if (look) {
            if (!shortage::spare(shortage::Stage, [&] { look_make(*look, look->level.number); })) {
                const int n = look->level.number;      // plain: the level is read again when she is there
                look->level = Level();
                look->level.number = n;
                look->made = true;
            }
        } else {
            shortage::spare(shortage::Relief, [&] {
                const auto set = relief_make(relief.todo, relief.level, module_dir(), [] { return false; }, 2);
                if (!set) return;
                std::lock_guard<std::mutex> lock(g_relief_mx);
                g_relief_done.push_back(set);
            });
            std::lock_guard<std::mutex> lock(g_looks_mx);
            g_looks_reliefs = false;
        }
    }
}

// Render thread: the things of a level she may walk into, made on a thread.
void look_prepare(int level) {
    if (g_level.number == level || g_looks.count(level)) return;
    auto l = std::make_shared<StageLook>();
    l->level.number = level;
    g_looks[level] = l;
    std::lock_guard<std::mutex> lock(g_looks_mx);
    g_looks_todo.push_back(l);
    if (g_looks_threads >= kLookThreads) return;
    ++g_looks_threads;
    if (shortage::spare(shortage::Stage, [] { std::thread(looks_work).detach(); }) || --g_looks_threads) return;
    for (auto& q : g_looks_todo) q->made = true;       // no thread to be had: she goes over all the same (look_given_up)
    g_looks_todo.clear();
}

// A level is about to start (its film, its loading picture): the stages that will lie beside it. They are read from their
// files alone, so nothing has to be there yet.
void looks_want(const int* levels, int n) {
    g_looks_want = 0;
    for (int i = 0; i < n; ++i) {
        g_looks_want |= 1u << (levels[i] & 31);
        look_prepare(levels[i]);
    }
}

// Behind the loading picture, before she can move: whoever turns round at once must not find a door shut. All parts of these
// to the card. Not longer than `most_ms`; what is late then goes on by itself (looks_tick).
double looks_await(const int* levels, int n, double most_ms) {
    LARGE_INTEGER fq, t0, t1;
    QueryPerformanceFrequency(&fq);
    QueryPerformanceCounter(&t0);
    const auto ms = [&] {
        QueryPerformanceCounter(&t1);
        return 1000.0 * (t1.QuadPart - t0.QuadPart) / fq.QuadPart;
    };
    for (int i = 0; i < n; ++i) look_prepare(levels[i]);
    for (bool all = false; !all && ms() < most_ms;) {
        all = true;
        for (int i = 0; i < n; ++i) {
            const auto it = g_looks.find(levels[i]);
            all = all && (it == g_looks.end() || it->second->made);
        }
        if (!all) Sleep(1);
    }
    for (int i = 0; i < n; ++i) {
        const auto it = g_looks.find(levels[i]);
        if (it == g_looks.end() || !it->second->made || !it->second->level.ok || it->second->step >= kLookSteps) continue;
        look_exchange(*it->second);
        while (it->second->step < kLookSteps) look_upload(g_level, *it->second, SIZE_MAX);
        look_exchange(*it->second);
        look_bind();
        ++g_params_gen;
    }
    return ms();
}
