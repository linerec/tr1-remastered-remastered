// The sea at Lara's Home (included by rock.cpp after the sky haze): a real sea out to the horizon, in place of the
// level's flat scrolling layers. How the big games do it, cheaply:
// - the waves: Tessendorf's FFT ocean (Sea of Thieves, Assassin's Creed IV, Crest, Atlas): ocean_spec.h's spectrum, three
//   grids of 256 x 256 waves (11, 67 and 420 m), run forward each frame by compute shaders (about a tenth of a
//   millisecond), calm and storm blended by the weather;
// - the surface: a geometry clipmap (Losasso and Hoppe; Crest's rings): a fine square round the eye, then rings, each
//   twice as coarse, twelve of them, out past the horizon; each ring follows the eye in steps of two of its cells, its
//   edge corners sliding onto the coarser ring's (no cracks); bent down by the earth's curve, so the sea itself makes
//   the horizon, where it really is (about 5 km from the beach);
// - the colour: home_ocean_glsl.h; the far haze in the picture's finish (rock.cpp kPostFix, uOcean).
// The level's old sea (its additive layers at the sea's level, found in the .TRG: Level::sea_draws) is left out while
// this one is drawn; where it lay (Level::sea_cells) and past the level to the east is where this one is (the sea map).
// Drawn once a frame at the first blended draw after the world (the layers of light added on top come after it), with
// depth, so the land in front hides it. [weather] ocean=0 turns it off (the old sea comes back).
namespace ocean {
using ocean_spec::kCascades;
constexpr int kDispUnit = 27, kDerUnit = 28, kMaskUnit = 29, kColUnit = 30, kDepUnit = 31, kFrothUnit = 127;
constexpr float kUnits = 435.f;                    // game units a metre (Lara is 1.75 m, 760 units)
constexpr double kEarthR = 6.371e6 * 435.0;        // the earth's radius (units)
constexpr int kRings = 12;
constexpr float kFarSeaX = 150.f * 1024.f;         // past the level's rooms, the sea goes on east of this (world x)
// The old water's dark body: a flat floor 0.6 click under the sea's level (laras_home shore.py and riverside.py: DEEP,
// -10.6 clicks), under the old sea's moving layers. Not a sea bed: off the coast the bed is below it (east of the
// promenade's edge, kCoastX); in the river (west of it) it is the river's only floor, and the river stays calm on it.
constexpr float kOldBody = 154.f;                  // units under the sea's level
constexpr float kCoastX = 171.f * 1024.f;           // the promenade's edge (world x)
constexpr float kFar = 1.25e7f;                    // the camera's far plane while the sea is drawn
constexpr GLenum kArr = 0x8C1A;                    // GL_TEXTURE_2D_ARRAY
const ocean_spec::Sea kCalm = {6.f, 60000.f, 6.f, 0.45f, 10.f}, kStorm = {10.5f, 70000.f, 4.f, 0.7f, 11.f};

struct Made {   // the spectra (a worker makes them once)
    std::vector<float> h[2];
    ocean_spec::Slopes sl[2];
    std::atomic<bool> done{false};
};
struct Places {
    GLint d_v = -1, d_p = -1, d_lev = -1, d_cam = -1, d_geo = -1, d_cas = -1, d_masko = -1, d_disp = -1, d_mask = -1,
          d_der = -1, d_var = -1, d_shade = -1, d_haze = -1, d_fog = -1, d_scene = -1, d_ip = -1, d_scol = -1,
          d_sdep = -1, d_res = -1, d_lut = -1, d_photo = -1, d_atm = -1, d_dbg = -1, d_dry = -1;
};
struct State {
    bool tried = false, ok = false;
    int N = 256, n = 128;
    float c0 = 64.f;   // the finest ring's cell (units)
    ocean_spec::Setup setup;
    Made* made = nullptr;
    bool uploaded = false;
    GLuint p_spec = 0, p_fft = 0, p_out = 0, p_draw = 0, p_surf = 0, p_sink = 0;
    GLuint h0[2] = {}, pk[2] = {}, disp = 0, der = 0, mask = 0, froth = 0;
    GLuint vao = 0, vbo = 0, ibo = 0;
    GLsizei ring_count = 0, full_count = 0;
    size_t ring_at[9] = {};
    GLint s_t = -1, s_l = -1, f_dir = -1, o_f = -1;
    Places at[2];                                   // of the rings and of the surf's own net
    GLint k_dep = -1, k_mask = -1, k_ip = -1, k_v = -1, k_scene = -1, k_masko = -1, k_sink = -1, k_dry = -1;
    int mask_level = -1000;
    size_t mask_cells = 0;
    float mask_o[4] = {};
    unsigned long long drawn = kNever, shown = kNever;
    double t_last = -1.0;
    bool fresh = true;
    int want = 1, haze = 10, foam = 100, shore = 100, debug = 0;
    std::vector<uint8_t> wet; int wet_x = 0, wet_z = 0;      // the sea's map as the processor asks it
    ULONGLONG asked = 0;
};
State s;

void settings() {
    const ULONGLONG t = GetTickCount64();
    if (s.asked && t - s.asked < 2000) return;
    s.asked = t;
    s.want = cfg_int(L"weather", L"ocean", 1);
    s.haze = cfg_int(L"weather", L"ocean_haze", 10);       // how much thinner the air is over the open sea
    s.foam = cfg_int(L"weather", L"ocean_foam", 100);      // the whitecaps (percent)
    s.shore = cfg_int(L"weather", L"ocean_shore", 100);    // the surf along the shore (percent)
    s.debug = cfg_testing() ? cfg_int(L"weather", L"ocean_debug", 0) : 0;   // (a test view: home_ocean_glsl.h uODbg)
    const int bank=cfg_int(L"weather", L"swash_debug", 0);
    if (bank>0) s.debug=10+(std::min)(2,bank);
}

// The sea this frame: Lara's Home (its old sea found), the sky by the hour drawn (the sea mirrors it), the camera known.
bool active(unsigned long long frame) {
    settings();
    return s.want != 0 && g_level.ok && g_level.number == 0 && !g_level.sea_draws.empty() && home_sky::live() &&
           home_sky::st.lut && home_sky::st.photo && g_cam_frame == frame && g.DispatchCompute && g.BindImageTexture &&
           g.MemoryBarrier && g.TexImage3D && g.GenerateMipmap && g.VertexAttribPointer && g.GenBuffers;
}

GLuint link(const StageSrc* st, int n, const char* what) {
    uint8_t key[32];
    prog_cache_key(st, static_cast<size_t>(n), nullptr, key);
    if (GLuint q = prog_cache_load(key)) return q;
    GLuint sh[2] = {};
    for (int i = 0; i < n; ++i) {
        sh[i] = compile(st[i].type, *st[i].src, what, 0);
        if (!sh[i]) {
            for (int j = 0; j < i; ++j) g.DeleteShader(sh[j]);
            return 0;
        }
    }
    GLuint q = g.CreateProgram();
    for (int i = 0; i < n; ++i) g.AttachShader(q, sh[i]);
    if (g_bin_cache_ok && g_src_salt.empty()) g.ProgramParameteri(q, GL_PROGRAM_BINARY_RETRIEVABLE_HINT_, 1);
    g.LinkProgram(q);
    GLint ok = 0;
    g.GetProgramiv(q, GL_LINK_STATUS, &ok);
    if (!ok) {
        char msg[2048] = {};
        g.GetProgramInfoLog(q, sizeof msg - 1, nullptr, msg);
        log("rock: the sea: %s does not link: %s", what, msg);
    }
    for (int i = 0; i < n; ++i) { g.DetachShader(q, sh[i]); g.DeleteShader(sh[i]); }
    if (!ok) { g.DeleteProgram(q); return 0; }
    prog_cache_save(key, q);
    return q;
}

// a 2D array texture of 3 layers at unit kDispUnit (left bound there)
void array_tex(GLuint& tex, GLenum ifmt, int levels, GLenum type, const void* data, bool mips) {
    with_texture(kDispUnit, kArr, tex, [&] {
        for (int l = 0, w = s.N; l < levels; ++l, w = w > 1 ? w / 2 : 1)
            g.TexImage3D(kArr, l, static_cast<GLint>(ifmt), w, w, kCascades, 0, GL_RGBA, type, l == 0 ? data : nullptr);
    });
    GLint active = 0;
    g.GetIntegerv(GL_ACTIVE_TEXTURE, &active);
    g.ActiveTexture(GL_TEXTURE0 + kDispUnit);
    g.BindTexture(kArr, tex);
    g.TexParameteri(kArr, GL_TEXTURE_MIN_FILTER, static_cast<GLint>(mips ? 0x2703 /*LINEAR_MIPMAP_LINEAR*/ : GL_NEAREST));
    g.TexParameteri(kArr, GL_TEXTURE_MAG_FILTER, static_cast<GLint>(mips ? GL_LINEAR : GL_NEAREST));
    g.TexParameteri(kArr, GL_TEXTURE_WRAP_S, static_cast<GLint>(GL_REPEAT));
    g.TexParameteri(kArr, GL_TEXTURE_WRAP_T, static_cast<GLint>(GL_REPEAT));
    g.TexParameteri(kArr, 0x813D /*GL_TEXTURE_MAX_LEVEL*/, levels - 1);
    if (mips) g.TexParameteri(kArr, 0x84FE /*GL_TEXTURE_MAX_ANISOTROPY*/, 16);
    g.ActiveTexture(static_cast<GLenum>(active));
}

// the places of the drawing program's uniforms
void places_of(GLuint q, Places& s) {
    auto L = [](GLuint q, const char* name) { return g.GetUniformLocation(q, name); };
    s.d_v = L(q, "uOV"); s.d_p = L(q, "uOP"); s.d_lev = L(q, "uOLev"); s.d_cam = L(q, "uOCam"); s.d_geo = L(q, "uOGeo");
    s.d_cas = L(q, "uOCas"); s.d_masko = L(q, "uOMaskO"); s.d_disp = L(q, "uODisp"); s.d_mask = L(q, "uOMask");
    s.d_der = L(q, "uODer"); s.d_var = L(q, "uOVar"); s.d_shade = L(q, "uOShade"); s.d_haze = L(q, "uOHaze");
    s.d_fog = L(q, "uOFog"); s.d_scene = L(q, "uOScene"); s.d_ip = L(q, "uOIP"); s.d_scol = L(q, "uOSceneCol");
    s.d_sdep = L(q, "uOSceneDep"); s.d_res = L(q, "uRes"); s.d_lut = L(q, "uAtmLut"); s.d_photo = L(q, "uAtmPhoto");
    s.d_atm = L(q, "uAtm");
    s.d_dbg = L(q, "uODbg");
    s.d_dry = L(q, "uODry");
}
void places() { places_of(s.p_draw, s.at[0]); places_of(s.p_surf, s.at[1]); }
std::string g_vs_words;                            // (a test's own words for the surface's corners)
GLuint surface_program(const std::string& words, bool surf_mesh = false) {
    std::string vs = g_vs_words.empty() ? std::string(ocean_glsl::kVs) : g_vs_words;
    GLint feels = 0; g.GetIntegerv(0x90D6 /*GL_MAX_VERTEX_SHADER_STORAGE_BLOCKS*/, &feels);
    const std::string own = std::string("#version 450 core\n") + (feels > 0 ? "#define LENS_PROBE\n" : "") + (surf_mesh ? "#define SURF_MESH\n" : "") + surf_glsl::kSwell + surf::kRead + "#define SWASH_WEST SURF_WEST\n";
    vs = own + vs.substr(vs.find('\n') + 1);
    const std::string fs = own + "uniform vec4 uRes;\n" +
                           "vec3 rk_dec(vec3 c) { return mix(c / 12.92, pow((c + 0.055) / 1.055, vec3(2.4)), step(vec3(0.04045), c)); }\n"
                           "vec3 rk_enc(vec3 l) { return mix(l * 12.92, 1.055 * pow(l, vec3(1.0 / 2.4)) - 0.055, step(vec3(0.0031308), l)); }\n" +
                           sky_glsl::kGlsl + words;
    const StageSrc d[2] = {{GL_VERTEX_SHADER, &vs}, {GL_FRAGMENT_SHADER, &fs}};
    return link(d, 2, "the sea's surface");
}
// A test: other words for the sea's colour while the game runs (testctl "sea").
void other_words() {
    const int turn = testctl::sea_turn().exchange(0);
    if (!turn || !s.ok) return;
    std::string folder = testctl::sea_file(); if (!folder.empty() && folder.back() != '/') folder += '/';
    std::string words = ocean_glsl::kFs; g_vs_words.clear();
    if (turn == 2) { std::ofstream(folder + "sea_fs.glsl", std::ios::binary) << words; std::ofstream(folder + "sea_vs.glsl", std::ios::binary) << ocean_glsl::kVs; surf::words(folder, true); whale::words(folder, true); murk::words(folder, true); return; }
    if (turn == 1) {
        const auto read = [&](const char* name, std::string& to) { std::ifstream f(folder + name, std::ios::binary); if (!f) return; std::stringstream all; all << f.rdbuf(); to = all.str(); };
        read("sea_fs.glsl", words); read("sea_vs.glsl", g_vs_words); surf::words(folder, false); whale::words(folder, false); murk::words(folder, false);
    }
    const GLuint q = words.empty() ? 0 : surface_program(words), r = q ? surface_program(words, true) : 0;
    log("rock: the sea in other words (%zu): %s", words.size(), q && r ? "taken" : "refused");
    if (q && r) { g.DeleteProgram(s.p_draw); g.DeleteProgram(s.p_surf); s.p_draw = q; s.p_surf = r; places(); }
}
bool build() {
    if (s.tried) { if (cfg_testing()) other_words(); return s.ok; }
    s.tried = true;
    const int tier = tier_now();
    s.N = tier >= 2 ? 256 : 128;
    s.n = tier >= 2 ? 128 : 64;
    s.c0 = tier >= 2 ? 64.f : 128.f;
    s.setup.n = s.N;
    int logn = 0;
    while ((1 << logn) < s.N) ++logn;
    // the programs
    const std::string spec = ocean_glsl::kSpecCs, out = ocean_glsl::kOutCs;
    const std::string fft = "#version 430 core\n#define OCEAN_N " + std::to_string(s.N) + "\n#define OCEAN_HALF " + std::to_string(s.N / 2) + "\n#define OCEAN_LOGN " +
                            std::to_string(logn) + "\n" + ocean_glsl::kFftCs;
    const StageSrc a[1] = {{GL_COMPUTE_SHADER_, &spec}}, b[1] = {{GL_COMPUTE_SHADER_, &fft}},
                   c[1] = {{GL_COMPUTE_SHADER_, &out}};
    s.p_spec = link(a, 1, "the waves' spectrum (compute)");
    s.p_fft = link(b, 1, "the waves' FFT (compute)");
    s.p_out = link(c, 1, "the waves' fields (compute)");
    s.p_draw = surface_program(ocean_glsl::kFs);
    s.p_surf = surface_program(ocean_glsl::kFs, true);
    const std::string kvs = ocean_glsl::kSinkVs, kfs = ocean_glsl::kSinkFs;
    const StageSrc k[2] = {{GL_VERTEX_SHADER, &kvs}, {GL_FRAGMENT_SHADER, &kfs}};
    s.p_sink = g.DepthFunc ? link(k, 2, "the old sea's floor sunk") : 0;   // (without it: the sea as it was)
    if (!s.p_spec || !s.p_fft || !s.p_out || !s.p_draw) {
        log("rock: the sea cannot be made here (its shaders); the level's own sea stays");
        return false;
    }
    auto L = [](GLuint q, const char* name) { return g.GetUniformLocation(q, name); };
    s.s_t = L(s.p_spec, "uOT"); s.s_l = L(s.p_spec, "uOL");
    s.f_dir = L(s.p_fft, "uODir");
    s.o_f = L(s.p_out, "uOF");
    places();
    if (const GLuint ks = s.p_sink) {
        s.k_dep = L(ks, "uOSceneDep"); s.k_mask = L(ks, "uOMask"); s.k_ip = L(ks, "uOIP"); s.k_v = L(ks, "uOV");
        s.k_scene = L(ks, "uOScene"); s.k_masko = L(ks, "uOMaskO"); s.k_sink = L(ks, "uOSink"); s.k_dry = L(ks, "uODry");
    }
    // the textures: the waves' working fields and what the surface reads (mipmapped)
    int levels = 0;
    for (int w = s.N; w >= 1; w /= 2) ++levels;
    array_tex(s.pk[0], GL_RGBA32F, 1, GL_FLOAT, nullptr, false);
    array_tex(s.pk[1], GL_RGBA32F, 1, GL_FLOAT, nullptr, false);
    array_tex(s.disp, GL_RGBA16F_, levels, GL_FLOAT, nullptr, true);
    array_tex(s.der, GL_RGBA16F_, levels, GL_FLOAT, nullptr, true);
    {
        const auto foam = froth::field();
        GLint align = 4, was = 0; g.GetIntegerv(GL_ACTIVE_TEXTURE, &was); g.GetIntegerv(0x0CF5 /*GL_UNPACK_ALIGNMENT*/, &align);
        g.ActiveTexture(GL_TEXTURE0 + kFrothUnit); g.GenTextures(1, &s.froth); g.BindTexture(GL_TEXTURE_2D, s.froth);
        g.TexImage2D(GL_TEXTURE_2D, 0, 0x8229 /*GL_R8*/, froth::side, froth::side, 0, 0x1903 /*GL_RED*/, GL_UNSIGNED_BYTE, foam.data());
        g.GenerateMipmap(GL_TEXTURE_2D);
        for (GLenum e : {0x2802u, 0x2803u}) g.TexParameteri(GL_TEXTURE_2D, e, static_cast<GLint>(GL_REPEAT));
        g.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, 0x2703); g.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, static_cast<GLint>(GL_LINEAR));
        g.TexParameteri(GL_TEXTURE_2D, 0x84FE, 16);
        g.ActiveTexture(static_cast<GLenum>(was));
    }
    // the surface's grid: (n + 1)^2 corners; its triangles: the full square, and the ring with its hole in each of the 9
    // places the finer ring can be (it steps by its own cells, the coarser by twice theirs)
    const int n = s.n, m = n + 1;
    std::vector<float> corners(static_cast<size_t>(m) * m * 2);
    for (int z = 0; z < m; ++z)
        for (int x = 0; x < m; ++x) {
            corners[(static_cast<size_t>(z) * m + x) * 2] = static_cast<float>(x);
            corners[(static_cast<size_t>(z) * m + x) * 2 + 1] = static_cast<float>(z);
        }
    std::vector<uint16_t> idx;
    auto cell = [&](int x, int z) {
        const uint16_t a0 = static_cast<uint16_t>(z * m + x), b0 = static_cast<uint16_t>(a0 + 1),
                       c0 = static_cast<uint16_t>(a0 + m), d0 = static_cast<uint16_t>(c0 + 1);
        const uint16_t t[6] = {a0, c0, b0, b0, c0, d0};
        idx.insert(idx.end(), t, t + 6);
    };
    for (int z = 0; z < n; ++z)
        for (int x = 0; x < n; ++x) cell(x, z);
    s.full_count = static_cast<GLsizei>(idx.size());
    for (int v = 0; v < 9; ++v) {
        s.ring_at[v] = idx.size() * 2;
        const int hx = n / 4 + v % 3 - 1, hz = n / 4 + v / 3 - 1;
        for (int z = 0; z < n; ++z)
            for (int x = 0; x < n; ++x)
                if (!(x >= hx && x < hx + n / 2 && z >= hz && z < hz + n / 2)) cell(x, z);
        if (v == 0) s.ring_count = static_cast<GLsizei>(idx.size() - s.ring_at[0] / 2);
    }
    GLint vao_was = 0, buf_was = 0;
    g.GetIntegerv(GL_VERTEX_ARRAY_BINDING_, &vao_was);
    g.GetIntegerv(0x8894 /*GL_ARRAY_BUFFER_BINDING*/, &buf_was);
    g.GenVertexArrays(1, &s.vao);
    g.GenBuffers(1, &s.vbo);
    g.GenBuffers(1, &s.ibo);
    g.BindVertexArray(s.vao);
    g.BindBuffer(0x8892 /*GL_ARRAY_BUFFER*/, s.vbo);
    g.BufferData(0x8892, static_cast<ptrdiff_t>(corners.size() * sizeof(float)), corners.data(), 0x88E4 /*GL_STATIC_DRAW*/);
    g.VertexAttribPointer(0, 2, GL_FLOAT, 0, 8, nullptr);
    g.EnableVertexAttribArray(0);
    g.BindBuffer(0x8893 /*GL_ELEMENT_ARRAY_BUFFER*/, s.ibo);
    g.BufferData(0x8893, static_cast<ptrdiff_t>(idx.size() * sizeof(uint16_t)), idx.data(), 0x88E4);
    g.BindVertexArray(static_cast<GLuint>(vao_was));
    g.BindBuffer(0x8892, static_cast<GLuint>(buf_was));
    // the spectra, on a worker (a few tens of milliseconds)
    s.made = new Made;
    Made* mk = s.made;
    const ocean_spec::Setup st = s.setup;
    shortage::spare(shortage::Sea, [&] {               // (without them it stays as flat as it is until they are there)
        std::thread([mk, st] {
            shortage::spare(shortage::Sea, [&] {
                ocean_spec::h0(st, kCalm, mk->h[0]);
                ocean_spec::h0(st, kStorm, mk->h[1]);
                mk->sl[0] = ocean_spec::slopes(st, kCalm);
                mk->sl[1] = ocean_spec::slopes(st, kStorm);
                mk->done.store(true);
            });
        }).detach();
    });
    log("rock: the sea: %d x %d waves in 3 grids, rings of %d x %d cells from %.0f units", s.N, s.N, n, n, s.c0);
    s.ok = true;
    return true;
}

bool spectra_ready() {
    if (s.uploaded) return true;
    if (!s.made || !s.made->done.load()) return false;
    array_tex(s.h0[0], GL_RGBA32F, 1, GL_FLOAT, s.made->h[0].data(), false);
    array_tex(s.h0[1], GL_RGBA32F, 1, GL_FLOAT, s.made->h[1].data(), false);
    s.made->h[0].clear(); s.made->h[0].shrink_to_fit();
    s.made->h[1].clear(); s.made->h[1].shrink_to_fit();
    log("rock: the sea: calm Hs %.2f m (mean square slope %.4f), storm Hs %.2f m", s.made->sl[0].hs,
        s.made->sl[0].total[0] + s.made->sl[0].total[1] + s.made->sl[0].total[2] + s.made->sl[0].sub, s.made->sl[1].hs);
    s.uploaded = true;
    return true;
}

// The sea map over the level's fog grid (1024 x 1024 units a texel) and a texel more all round: r where the sea is
// (under the old sea's layers and a cell more round them, and everywhere east of kFarSeaX: the rooms there that are
// not under the old sea are the sky's, the clouds and the gulls, and the land above the water, which hides it), g its
// depth (to 32 m: to the shallowest floor below the water or just above it, the beach; none: open sea), b 255 where
// the water is calm (the river: its floor the old water's dark body; no surf along it). Clamped at its edges, so beyond
// the level the sea goes on east of kFarSeaX, and nowhere west of it.
struct Basin { short v, u; const char* water; };
constexpr Basin kBasins[] = {
#include "basin_sea.inl"
};
bool mask_ready() {
    const Level& L = g_level;
    if (s.mask && s.mask_level == L.number && s.mask_cells == L.sea_cells.size()) return true;
    const int nx = L.nx, nz = L.nz;
    int mx = nx + 2, mz = nz + 2;
    if (L.number == 0) {                               // (the harbour lies far beyond the level's own rooms: as far as its basins and the calm before them)
        mx = max(mx, 512 - 180 - static_cast<int>(floorf(L.x0 / 1024.f)) + 2);
        mz = max(mz, kBasins[sizeof kBasins / sizeof *kBasins - 1].v + 488 - static_cast<int>(floorf(L.z0 / 1024.f)) + 3);
    }
    if (nx <= 0 || nz <= 0 || L.speck_floors.size() != static_cast<size_t>(nx) * nz * 4) return false;
    const Atmos* at = atmos_of(L.number);
    const float sea_y = at && at->sea_y != 0.f ? at->sea_y : 5120.f;
    std::vector<uint8_t> sea(static_cast<size_t>(nx) * nz, 0), px(static_cast<size_t>(mx) * mz * 4, 0);
    const int cx0 = static_cast<int>(floorf(L.x0 / 1024.f)), cz0 = static_cast<int>(floorf(L.z0 / 1024.f));
    for (size_t k = 0; k + 1 < L.sea_cells.size(); k += 2) {
        const int ix = L.sea_cells[k] - cx0, iz = L.sea_cells[k + 1] - cz0;
        if (ix >= 0 && iz >= 0 && ix < nx && iz < nz) sea[static_cast<size_t>(iz) * nx + ix] = 1;
    }
    int cells = 0;
    for (int jz = 0; jz < mz; ++jz)
        for (int jx = 0; jx < mx; ++jx) {
            const int ix = jx - 1, iz = jz - 1;
            const bool inside = ix >= 0 && iz >= 0 && ix < nx && iz < nz;
            bool on = L.x0 + 1024.f * ix + 512.f >= kFarSeaX;
            for (int dz = -1; dz <= 1 && !on; ++dz)
                for (int dx = -1; dx <= 1 && !on; ++dx) {
                    const int x = ix + dx, z = iz + dz;
                    on = x >= 0 && z >= 0 && x < nx && z < nz && sea[static_cast<size_t>(z) * nx + x];
                }
            float top = 1e9f;
            bool calm = false;
            if (inside) {
                const float* fl = &L.speck_floors[(static_cast<size_t>(iz) * nx + ix) * 4];
                const bool coast = L.x0 + 1024.f * ix + 512.f >= kCoastX;
                for (int m = 0; m < 4; ++m) {
                    if (!(fl[m] < 1e7f && fl[m] > sea_y - 2048.f)) continue;
                    const bool body = fabsf(fl[m] - (sea_y + kOldBody)) < 8.f;
                    if (coast && body) continue;
                    if (fl[m] < top) { top = fl[m]; calm = body; }
                }
            }
            const float depth = top < 1e8f ? max(0.f, (top - sea_y) / kUnits) : 30.f;
            uint8_t* const o = &px[(static_cast<size_t>(jz) * mx + jx) * 4];
            o[0] = on ? 255 : 0;
            o[1] = static_cast<uint8_t>(min(255.f, depth / 32.f * 255.f + 0.5f));
            o[2] = calm ? 255 : 0;
            o[3] = 255;
            cells += on && inside;
        }
    // The harbour's basins have the town's own still water (basin_sea.inl): the sea's crests stood out of it.
    int basin = 0;
    if (L.number == 0) for (const Basin& b : kBasins) {
        const int jz = b.v + 488 - cz0 + 1;
        for (int i = 0; b.water[i]; ++i) {
            const int jx = b.u + i - 180 - cx0 + 1;
            const char c = b.water[i];
            if (c == ' ' || jx < 0 || jz < 0 || jx >= mx || jz >= mz) continue;
            uint8_t* const o = &px[(static_cast<size_t>(jz) * mx + jx) * 4];
            const bool own = c >= 'a';
            o[2] = max(o[2], static_cast<uint8_t>(own ? 255 : (c - '0') * 28));
            if (own) o[3] = static_cast<uint8_t>((c - 'a') * 17);
            if (own || c == '9') o[1] = 0;             // (its troughs stay over the other water: kVs)
            ++basin;
        }
    }
    if (L.number == 0) log("rock: the sea's map %d x %d, %d blocks of the harbour's basins and their mouths in it", mx, mz, basin);
    if (cfg_testing() && cfg_int(L"weather", L"ocean_debug", 0) == 9) {   // (a test: the map as a picture, 1\ocean_map.ppm)
        FILE* f = nullptr;
        if (_wfopen_s(&f, L"ocean_map.ppm", L"wb") == 0 && f) {
            fprintf(f, "P6 %d %d 255\n", mx, mz);
            for (int jz = mz - 1; jz >= 0; --jz)
                for (int jx = 0; jx < mx; ++jx) {
                    const uint8_t* q = &px[(static_cast<size_t>(jz) * mx + jx) * 4];
                    const int ix = jx - 1, iz = jz - 1;
                    const bool rooms = ix >= 0 && iz >= 0 && ix < nx && iz < nz && L.speck_floors[(static_cast<size_t>(iz) * nx + ix) * 4] < 1e7f;
                    const uint8_t c[3] = {q[0], q[1], static_cast<uint8_t>(rooms ? 255 : 0)};
                    fwrite(c, 1, 3, f);
                }
            fclose(f);
            log("rock: the sea's map written (x0 %d z0 %d, a pixel 1024 units, north up)", L.x0 - 1024, L.z0 - 1024);
        }
    }
    with_texture(kMaskUnit, GL_TEXTURE_2D, s.mask, [&] {
        g.TexImage2D(GL_TEXTURE_2D, 0, static_cast<GLint>(0x8058 /*GL_RGBA8*/), mx, mz, 0, GL_RGBA, GL_UNSIGNED_BYTE, px.data());
        g.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, static_cast<GLint>(GL_CLAMP_TO_EDGE));
        g.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, static_cast<GLint>(GL_CLAMP_TO_EDGE));
    });
    if(L.number==0) boat::mask(px.data(),mx,mz,float(L.x0)-1024,float(L.z0)-1024); // JOY boat
    s.mask_level = L.number;
    s.wet.assign(static_cast<size_t>(mx) * mz, 0); s.wet_x = mx; s.wet_z = mz;
    for (size_t i = 0; i < s.wet.size(); ++i) s.wet[i] = px[i * 4] > 127 && px[i * 4 + 3] > 127;
    s.mask_cells = L.sea_cells.size();
    s.mask_o[0] = static_cast<float>(L.x0) - 1024.f;
    s.mask_o[1] = static_cast<float>(L.z0) - 1024.f;
    s.mask_o[2] = 1.f / (1024.f * mx);
    s.mask_o[3] = 1.f / (1024.f * mz);
    log("rock: the sea's map: %d x %d cells, %d of them sea (%zu draws of the old sea left out)", nx, nz, cells,
        L.sea_draws.size());
    return true;
}

// Is the lens under water, and how far? Once a picture. Where the shore's waves are worked out their own surface counts, elsewhere the tide's.
void lens(unsigned long long frame) {
    static unsigned long long done = kNever;
    if (done == frame) return;
    done = frame;
    auto& l = murk::lens; l = murk::Lens{};
    if (!murk::on || g_cam_frame != frame || !g_level.ok || g_level.number != 0 || city::under_town || images::peeking()) return;
    const float X = g_fx.view[3], Y = g_fx.view[7], Z = g_fx.view[11], x = X - city::kX * 1024.f, z = Z - city::kZ * 1024.f;
    const float still = tide::sea(x, z); float top = still;                        // (the town's units, up)
    if (2560.f - Y > top + 434.f) return;
    if (murk::felt.good(x / 434.f, z / 434.f)) top = murk::felt.here * 434.f - 2560.f;
    else if (const auto w = swash::at(x, z); w.valid && w.depth > .06f) top = w.surface;
    const float under = (top - (2560.f - Y)) / 434.f;
    if (under < -.20f) return;
    const float probe = (std::max)(Y, 2560.f - still + 60.f);
    bool wet = Z > city::kZ * 1024.f && city::ready() && city::sunk(X, probe, Z);
    if (!wet && !s.wet.empty()) {
        const int i = int(std::floor((X - s.mask_o[0]) / 1024.f)), k = int(std::floor((Z - s.mask_o[1]) / 1024.f));
        wet = i >= 0 && k >= 0 && i < s.wet_x && k < s.wet_z && s.wet[size_t(k) * s.wet_x + i];
    }
    if (!wet) return;
    l.under = under; l.level = (top + 2560.f) / 434.f; l.share = 1 - (Z > city::kZ * 1024.f && city::ready() ? city::own_light(x, 2560.f - Y, z) : 0.f); l.in = under > 0;
    murk::brew();
}

// The air is thinner over the open sea; fog is not.
float thin() { const float h = s.haze > 0 ? static_cast<float>(s.haze) : 1.f; return h + (1.f - h) * sky::smooth(0.f, .22f, city_pass::old_fog()); }
float storm_share() { return home_sky::st.u[7][3]; }   // (ATM_SUNP.w: the sea's roughness by the weather)

// the waves this frame: the spectrum run forward, the two FFT passes, the fields and their mips
void simulate() {
    const double now = fog_seconds();
    boat::weather(now,storm_share(),home_night::light.hour); // JOY boat
    float dt = s.t_last < 0.0 ? 0.f : static_cast<float>(now - s.t_last);
    s.t_last = now;
    dt = dt < 0.f ? 0.f : (dt > 0.25f ? 0.25f : dt);
    const float T = s.setup.period;
    const int N = s.N;
    const float ot[4] = {static_cast<float>(fmod(now, static_cast<double>(T))), storm_share(), 6.2831853f / T,
                         static_cast<float>(N)};
    const float ol[4] = {s.setup.size[0], s.setup.size[1], s.setup.size[2], s.setup.chop};
    g.UseProgram(s.p_spec);
    g.ProgramUniform4fv(s.p_spec, s.s_t, 1, ot);
    g.ProgramUniform4fv(s.p_spec, s.s_l, 1, ol);
    g.BindImageTexture(0, s.h0[0], 0, 1, 0, 0x88B8 /*GL_READ_ONLY*/, GL_RGBA32F);
    g.BindImageTexture(1, s.h0[1], 0, 1, 0, 0x88B8, GL_RGBA32F);
    g.BindImageTexture(2, s.pk[0], 0, 1, 0, 0x88BA /*GL_READ_WRITE*/, GL_RGBA32F);
    g.BindImageTexture(3, s.pk[1], 0, 1, 0, 0x88BA, GL_RGBA32F);
    g.DispatchCompute(static_cast<GLuint>(N / 16), static_cast<GLuint>(N / 16), kCascades);
    g.MemoryBarrier(0x20 /*GL_SHADER_IMAGE_ACCESS_BARRIER_BIT*/);
    g.UseProgram(s.p_fft);
    for (int dir = 0; dir < 2; ++dir) {
        g.ProgramUniform1iv(s.p_fft, s.f_dir, 1, &dir);
        g.DispatchCompute(static_cast<GLuint>(N), 1, kCascades);
        g.MemoryBarrier(0x20);
    }
    g.UseProgram(s.p_out);
    const float of[4] = {expf(-dt / 2.2f), 0.55f, 1.6f, s.fresh ? 1.f : 0.f};
    s.fresh = false;
    g.ProgramUniform4fv(s.p_out, s.o_f, 1, of);
    g.BindImageTexture(4, s.disp, 0, 1, 0, 0x88BA, GL_RGBA16F_);
    g.BindImageTexture(5, s.der, 0, 1, 0, 0x88B9 /*GL_WRITE_ONLY*/, GL_RGBA16F_);
    g.DispatchCompute(static_cast<GLuint>(N / 16), static_cast<GLuint>(N / 16), kCascades);
    g.MemoryBarrier(0xFFFFFFFFu);
    g.ActiveTexture(GL_TEXTURE0 + kDerUnit);
    g.BindTexture(kArr, s.der);
    g.GenerateMipmap(kArr);
    g.ActiveTexture(GL_TEXTURE0 + kDispUnit);
    g.BindTexture(kArr, s.disp);
    g.GenerateMipmap(kArr);
}

// the surface: the rings round the eye, finest first
void surface(bool copy) {
    const GLuint q = s.p_draw;
    const float* V = g_fx.view;
    const double ex = V[3], ey = V[7], ez = V[11];
    const Atmos* at = atmos_of(0);
    const float sea_y = at && at->sea_y != 0.f ? at->sea_y : 5120.f;
    const float cam[4] = {static_cast<float>(ex), static_cast<float>(ey), static_cast<float>(ez), sea_y};
    const int n = s.n;
    const float geo[4] = {static_cast<float>(1.0 / (2.0 * kEarthR)), kUnits, 0.72f, 1.f / (0.35f * n)};
    float cas[12];
    for (int i = 0; i < kCascades; ++i) {
        const float L = s.setup.size[i] * kUnits;
        cas[i * 4 + 0] = 1.f / L;
        cas[i * 4 + 1] = L / static_cast<float>(s.N);
        cas[i * 4 + 2] = i == 0 ? 1.f : (i == 1 ? 0.8f : 0.55f);   // (the shallows calm the short waves most)
        cas[i * 4 + 3] = static_cast<float>(s.N);
    }
    const float st_k = storm_share();
    float var[24];
    for (int c = 0; c < kCascades; ++c)
        for (int l = 0; l < 8; ++l)
            var[c * 8 + l] = s.made->sl[0].lost[c][l] * (1.f - st_k) + s.made->sl[1].lost[c][l] * st_k;
    const float sub = s.made->sl[0].sub * (1.f - st_k) + s.made->sl[1].sub * st_k;
    const GLboolean srgb = g.IsEnabled(GL_FRAMEBUFFER_SRGB_);
    const float shade[4] = {sub, 1.6f * s.foam / 100.f, thin(), srgb ? 0.f : 1.f};
    const float* fu = far_uniform();
    const float haze[4] = {fu[0], fu[3], g_far_reach, copy ? s.shore / 100.f : 0.f};
    float fog[4] = {g_sky.fog[0], g_sky.fog[1], g_sky.fog[2], 0.f};
    if (home_sky::st.haze[3] > 0.5f) home_sky::tint(fog);
    const float scene[4] = {static_cast<float>(g_sc.vp[0]), static_cast<float>(g_sc.vp[1]),
                            static_cast<float>(g_sc.vp[2] > 0 ? g_sc.vp[2] : 1), static_cast<float>(g_sc.vp[3] > 0 ? g_sc.vp[3] : 1)};
    GLint vp[4] = {};
    g.GetIntegerv(GL_VIEWPORT_, vp);
    const float res[4] = {1.f / static_cast<float>(vp[2] > 0 ? vp[2] : 1), 1.f / static_cast<float>(vp[3] > 0 ? vp[3] : 1), 0.f, 0.f};
    float facts[4][4]; surf::facts(facts);
    const bool surf_on = surf::live() && s.p_surf && copy && facts[0][0] > .5f && city_pass::streets(frame_id());
    if (!surf_on) facts[0][0] = 0;
    {   // the great whale: for whoever stands in the sea on such a night and looks out over it
        const uint8_t* const her = tr1::lara_item(); bool invited = false; float at_[2] = {};
        if (her && surf_on) {
            const int32_t* const p_ = reinterpret_cast<const int32_t*>(her + tr1::ITEM_POS_X); at_[0] = float((p_[0] - city::kX * 1024.) / 434.); at_[1] = float((p_[2] - city::kZ * 1024.) / 434.);
            const float deep_ = (float(p_[1]) - 5120.f) / 434.f + facts[1][0];          // over her boots
            invited = seaglow::current.load() > .45f && deep_ > .22f && at_[0] > 790.f && at_[1] > 4.f && at_[1] < 196.f && V[8] * g_cam_proj[11] > .66f && !filmplay::live();
        }
        whale::step(s.t_last, seaglow::evening.load(), at_[0], at_[1], facts[1][0], invited); seaglow::hush = whale::hush();
    }
    facts[1][3] = seaglow::now(); facts[3][3] = -1;
    {   // on a strong night, every now and then, two dolphins come by along the shore, drawn in light
        static double began = -1; static int round_ = 0; const double t = s.t_last;
        if (seaglow::now() < .45f) began = -1; else if (began < 0 || t < began) { began = t; round_ = 0; }
        if (began >= 0) {
            const double due = 26 + 310. * round_, since = t - began - due;
            if (since > 72) ++round_; else if (since >= 0) { facts[3][0] = 868.f - 4.f * float(round_ % 3); facts[3][1] = round_ % 2 ? -40.f : 214.f; facts[3][2] = round_ % 2 ? 1.f : -1.f; facts[3][3] = float(since); }
        }
    }
    float great[whale::kFacts][4]; whale::facts(great);
    const auto tell = [&](GLuint q, const Places& at_) {
    g.UseProgram(q);
    g.ProgramUniform4fv(q, at_.d_v, 4, V);
    g.ProgramUniformMatrix4fv(q, at_.d_p, 1, 0, g_cam_proj);
    g.ProgramUniform4fv(q, at_.d_cam, 1, cam);
    g.ProgramUniform4fv(q, at_.d_geo, 1, geo);
    g.ProgramUniform4fv(q, at_.d_cas, 3, cas);
    g.ProgramUniform4fv(q, at_.d_masko, 1, s.mask_o);
    g.ProgramUniform4fv(q, at_.d_var, 6, var);
    g.ProgramUniform4fv(q, at_.d_shade, 1, shade);
    g.ProgramUniform4fv(q, at_.d_haze, 1, haze);
    g.ProgramUniform4fv(q, at_.d_fog, 1, fog);
    g.ProgramUniform4fv(q, at_.d_scene, 1, scene);
    g.ProgramUniformMatrix4fv(q, at_.d_ip, 1, 0, g_cam_ip);
    g.ProgramUniform4fv(q, at_.d_res, 1, res);
    const float dbg[4] = {static_cast<float>(s.debug), 0.f, 0.f, 0.f};
    g.ProgramUniform4fv(q, at_.d_dbg, 1, dbg);
    float visits[11][4] = {};
    city::sea_cues(visits);
    g.ProgramUniform4fv(q, 99, 11, visits[0]);
    boat::Now craft{}; // JOY boat
    const bool inWater=boat::now(craft) && craft.p[1]>sea_y-440;
    const float dryBoat[]={craft.p[0],craft.p[2],inWater?sinf(craft.yaw):0.f,inWater?cosf(craft.yaw):0.f};
    g.ProgramUniform4fv(q,110,1,dryBoat);
    float coast[3][4] = {}; city::shore(coast); coast[0][0] = float(fmod(s.t_last,3600.)); coast[0][1] = tide::now(); coast[0][3] = home_night::light.hour; { float stand[4]; surf::stand(stand); g.ProgramUniform4fv(q, 123, 1, stand); const float glass[4] = {murk::lens.in ? 1.f : 0.f, murk::lens.share, 0, 0}; g.ProgramUniform4fv(q, 124, 1, glass); } g.ProgramUniform4fv(q, 96, 3, coast[0]);
    float dry[4] = {};
    city::hold(dry);
    g.ProgramUniform4fv(q, at_.d_dry, 1, dry);
    const GLint ud = kDispUnit, ur = kDerUnit, um = kMaskUnit, uc = kColUnit, up = kDepUnit;
    g.ProgramUniform1iv(q, at_.d_disp, 1, &ud);
    g.ProgramUniform1iv(q, at_.d_der, 1, &ur);
    g.ProgramUniform1iv(q, at_.d_mask, 1, &um);
    g.ProgramUniform1iv(q, at_.d_scol, 1, &uc);
    g.ProgramUniform1iv(q, at_.d_sdep, 1, &up);
    home_sky::bind(q, at_.d_lut, at_.d_photo, at_.d_atm); clouds::bind(q);
    g.ProgramUniform4fv(q, 111, 4, facts[0]); g.ProgramUniform4fv(q, 115, whale::kFacts, great[0]);
    };
    if (surf_on && seaglow::now() > .004f) {
        const double corner[3] = {city::kX * 1024., 5120., city::kZ * 1024.}; surf::shore(V, g_cam_ip, corner, haze, g_sc.dep, g_sc.col, !srgb);
    }
    const double corner_[3] = {city::kX * 1024., 5120., city::kZ * 1024.}; if (whale::on()) whale::light(V, g_cam_ip, corner_, haze, g_sc.dep, g_sc.col, !srgb);
    if (surf_on) tell(s.p_surf, s.at[1]);
    tell(q, s.at[0]);
    g.ActiveTexture(GL_TEXTURE0 + kFrothUnit); g.BindTexture(GL_TEXTURE_2D, s.froth);
    g.ActiveTexture(GL_TEXTURE0 + kDispUnit); g.BindTexture(kArr, s.disp);
    g.ActiveTexture(GL_TEXTURE0 + kDerUnit); g.BindTexture(kArr, s.der);
    g.ActiveTexture(GL_TEXTURE0 + kMaskUnit); g.BindTexture(GL_TEXTURE_2D, s.mask);
    g.ActiveTexture(GL_TEXTURE0 + kColUnit); g.BindTexture(GL_TEXTURE_2D, copy ? g_sc.col : 0);
    g.ActiveTexture(GL_TEXTURE0 + kDepUnit); g.BindTexture(GL_TEXTURE_2D, copy ? g_sc.dep : 0);
    g.BindVertexArray(s.vao);
    murk::feel(&city_pass::gl_proc, float((ex - city::kX * 1024.) / 434.), float((ez - city::kZ * 1024.) / 434.));
    // how far to go: the horizon from the eye's height (and a margin for the waves), past it the sea is hidden behind
    // itself
    const double h = max(50.0, static_cast<double>(sea_y) - ey + 400.0);
    const double horizon = sqrt(2.0 * kEarthR * h);
    double prev_x = 0.0, prev_z = 0.0;
    const GLenum src = st().src, dst = st().dst;       // at the mouths of the harbour's basins it is laid over the town's own water (vShare)
    st_enable(GL_BLEND, true);
    st_blend_func(0x0302 /*GL_SRC_ALPHA*/, 0x0303);
    for (int i = 0; i < kRings; ++i) {
        const double c = static_cast<double>(s.c0) * static_cast<double>(1 << i);
        const double cx = floor(ex / (2.0 * c) + 0.5) * 2.0 * c, cz = floor(ez / (2.0 * c) + 0.5) * 2.0 * c;
        if (i > 0 && c * n / 4.0 > horizon * 1.3) break;
        const float lev[4] = {static_cast<float>(cx - c * n / 2.0), static_cast<float>(cz - c * n / 2.0),
                              static_cast<float>(c), static_cast<float>(n)};
        g.ProgramUniform4fv(q, s.at[0].d_lev, 1, lev);
        if (i == 0) {
            g.DrawElements(GL_TRIANGLES, s.full_count, 0x1403 /*GL_UNSIGNED_SHORT*/, nullptr);
        } else {
            const int dx = static_cast<int>(floor((prev_x - cx) / c + 0.5)), dz = static_cast<int>(floor((prev_z - cz) / c + 0.5));
            const int v = (dx < -1 ? -1 : dx > 1 ? 1 : dx) + 1 + 3 * ((dz < -1 ? -1 : dz > 1 ? 1 : dz) + 1);
            g.DrawElements(GL_TRIANGLES, s.ring_count, 0x1403, reinterpret_cast<const void*>(s.ring_at[v]));
        }
        prev_x = cx;
        prev_z = cz;
    }
    if (surf_on) {                                  // the beach's own water, on its own finer net
        surf::bind(); g.UseProgram(s.p_surf); surf::mesh(); g.BindVertexArray(s.vao); murk::fed();
        const auto& sky_ = home_sky::st.now; const float sun[4] = {float(sky_.sun.x), -float(sky_.sun.y), float(sky_.sun.z), (1.f - sky::dull(weather::cloud())) * sky::smooth(-.02f, .01f, sky::elevation(sky_.sun))},
                    sun_c[4] = {float(sky_.sun_c.x), float(sky_.sun_c.y), float(sky_.sun_c.z), 0}, amb[4] = {float(sky_.amb.x), float(sky_.amb.y), float(sky_.amb.z), 0}; const double corner[3] = {city::kX * 1024., 5120., city::kZ * 1024.};
        const float hz[4] = {haze[0], haze[1], 0, 0};
        if (!murk::lens.in) surf::spray(V, g_cam_proj, corner, sun, sun_c, amb, hz, fog, !srgb);
        g.UseProgram(q);
    }
    murk::fed();
    if (whale::on()) whale::body(V, g_cam_proj, corner_, haze, !srgb);
    st_blend_func(src, dst);
    st_enable(GL_BLEND, false);
}

// What lies under the old sea's level, out from the eye, and the old water's dark body anywhere, to the back (kSinkFs):
// the waves' troughs go below them, and they showed through as dark specks. The state as draw() set it: depth test
// and writes on, no blending, no culling; the depth test's function and the blending's back after.
void sink() {
    if (!s.p_sink) return;
    const GLuint k = s.p_sink;
    const Atmos* at = atmos_of(0);
    const float sea_y = at && at->sea_y != 0.f ? at->sea_y : 5120.f;
    const float scene[4] = {static_cast<float>(g_sc.vp[0]), static_cast<float>(g_sc.vp[1]),
                            static_cast<float>(g_sc.vp[2] > 0 ? g_sc.vp[2] : 1), static_cast<float>(g_sc.vp[3] > 0 ? g_sc.vp[3] : 1)};
    const float sk[4] = {sea_y, 2500.f, 16.f, kOldBody};
    const GLint um = kMaskUnit, up = kDepUnit;
    g.UseProgram(k);
    g.ProgramUniform1iv(k, s.k_dep, 1, &up);
    g.ProgramUniform1iv(k, s.k_mask, 1, &um);
    g.ProgramUniformMatrix4fv(k, s.k_ip, 1, 0, g_cam_ip);
    g.ProgramUniform4fv(k, s.k_v, 4, g_fx.view);
    g.ProgramUniform4fv(k, s.k_scene, 1, scene);
    g.ProgramUniform4fv(k, s.k_masko, 1, s.mask_o);
    g.ProgramUniform4fv(k, s.k_sink, 1, sk);
    const float ebb[4] = {tide::now(), 0, 0, 0}; g.ProgramUniform4fv(k, 50, 1, ebb);
    float dry[4] = {};
    city::hold(dry);
    g.ProgramUniform4fv(k, s.k_dry, 1, dry);
    g.ActiveTexture(GL_TEXTURE0 + kMaskUnit); g.BindTexture(GL_TEXTURE_2D, s.mask);
    g.ActiveTexture(GL_TEXTURE0 + kDepUnit); g.BindTexture(GL_TEXTURE_2D, g_sc.dep);
    GLint func = 0x0201 /*GL_LESS*/;
    g.GetIntegerv(0x0B74 /*GL_DEPTH_FUNC*/, &func);
    const GlState& t = st();
    const GLenum src = t.src, dst = t.dst;
    st_enable(GL_BLEND, true);
    st_blend_func(0 /*GL_ZERO*/, 1 /*GL_ONE*/);
    g.DepthFunc(0x0207 /*GL_ALWAYS*/);
    g.BindVertexArray(s.vao);
    g.DrawArraysInstanced(GL_TRIANGLES, 0, 3, 1);
    g.DepthFunc(static_cast<GLenum>(func));
    st_blend_func(src, dst);
    st_enable(GL_BLEND, false);
}

// Is any of it in the picture? In most streets of the city not a drop, and it cost a millisecond all the same. A flat sheet as high as the
// highest crest is laid over the world first, seen by nobody; whoever sees the sea (or anything under its level) looks through that sheet.
// The card itself decides then, in the same picture, whether the waves are drawn: we never wait and nothing comes late. What it answered
// for the last pictures we read as well, when it is there: hidden eight times on end, the waves are not worked out at all.
struct Sight {
    void(RK_API* Begin)(GLenum, GLuint) = nullptr;
    void(RK_API* End)(GLenum) = nullptr;
    void(RK_API* If)(GLuint, GLenum) = nullptr;
    void(RK_API* EndIf)() = nullptr;
    GLuint query[4] = {}, p = 0;
    GLint v = -1, proj = -1, high = -1, at = -1, masko = -1, mask = -1;
    int turn = 0, hidden = 0;                      // hidden: how many pictures on end
    unsigned asked = 0, seen = 0;                  // for the log
    bool out[4] = {}, tried = false, ok = false;   // out: no answer read yet
} sight;
constexpr float kCrest = 4.f * kUnits;             // storm waves are 2 m from trough to crest on the average, the highest twice that
const char* const kSightVs = R"GLSL(#version 430 core
uniform vec4 uOV[4];
uniform mat4 uOP;
uniform float uHigh;           // the sheet's height from the eye (down is more)
out vec3 vQ;
void main() {
    vec3 q = vec3(float(gl_VertexID & 1)*2.4e7-1.2e7, uHigh, float(gl_VertexID >> 1)*2.4e7-1.2e7);
    vQ = q;
    gl_Position = uOP * vec4(dot(uOV[0].xyz,q),dot(uOV[1].xyz,q),dot(uOV[2].xyz,q),1.);
}
)GLSL";
// A sunken road or the river's bed in the town lies under the sheet as well, but there is no sea. So the sea's own map is asked, all the way
// from the sheet down to the sea's level, one and a half blocks to every side.
const char* const kSightFs = R"GLSL(#version 430 core
in vec3 vQ;
uniform vec4 uAt;              // the eye's x and z, the sea's level from the eye, the sheet's
uniform vec4 uOMaskO;
uniform sampler2D uOMask;
out vec4 none;
float sea(vec2 p) { vec4 m = texture(uOMask,(p-uOMaskO.xy)*uOMaskO.zw); return m.r*m.a; }
void main() {
    float any_ = 0.;
    for (int i=0;i<8;++i) {
        vec2 p = uAt.xy+vQ.xz*mix(1.,uAt.z/uAt.w,float(i)/7.);
        any_ = max(any_,max(max(sea(p),max(sea(p+vec2(1536.,0.)),sea(p-vec2(1536.,0.)))),max(sea(p+vec2(0.,1536.)),sea(p-vec2(0.,1536.)))));
    }
    if (any_ < .02) discard;
    none = vec4(0.);
}
)GLSL";
bool sight_begin(float sea_y) {
    Sight& w = sight;
    if (!w.tried) {
        w.tried = true;
        w.ok = load(w.Begin, "glBeginQuery") && load(w.End, "glEndQuery") && load(w.If, "glBeginConditionalRender") && load(w.EndIf, "glEndConditionalRender") && g.GenQueries && g.GetQueryObjectiv;
        const std::string vs = kSightVs, fs = kSightFs;
        const StageSrc k[2] = {{GL_VERTEX_SHADER, &vs}, {GL_FRAGMENT_SHADER, &fs}};
        w.p = w.ok ? link(k, 2, "is the sea in sight") : 0;
        w.ok = w.p != 0;
        if (w.ok) {
            g.GenQueries(4, w.query);
            w.v = g.GetUniformLocation(w.p, "uOV"); w.proj = g.GetUniformLocation(w.p, "uOP"); w.high = g.GetUniformLocation(w.p, "uHigh");
            w.at = g.GetUniformLocation(w.p, "uAt"); w.masko = g.GetUniformLocation(w.p, "uOMaskO"); w.mask = g.GetUniformLocation(w.p, "uOMask");
        }
    }
    for (int i = 1; w.ok && i <= 4; ++i) {         // the oldest first
        const int k = (w.turn + i) & 3;
        GLint there = 0, any = 1;
        if (w.out[k]) g.GetQueryObjectiv(w.query[k], GL_QUERY_RESULT_AVAILABLE_, &there);
        if (!there) continue;
        g.GetQueryObjectiv(w.query[k], GL_QUERY_RESULT_, &any);
        w.out[k] = false;
        ++w.asked;
        w.seen += any != 0;
        w.hidden = any ? 0 : w.hidden + 1;
    }
    const float high = sea_y - kCrest - g_fx.view[7];
    // At the water's edge and in it: always. And the first time, for the foam has to begin somewhere.
    if (!w.ok || s.fresh || high < 128.f || (card::trial & 64)) { w.hidden = 0; return false; }
    const GlState& t = st();
    const GLenum src = t.src, dst = t.dst;
    st_enable(GL_BLEND, true);
    st_blend_func(0 /*GL_ZERO*/, 1 /*GL_ONE*/);
    st_depth_mask(false);
    g.UseProgram(w.p);
    g.ProgramUniform4fv(w.p, w.v, 4, g_fx.view);
    g.ProgramUniformMatrix4fv(w.p, w.proj, 1, 0, g_cam_proj);
    g.ProgramUniform1fv(w.p, w.high, 1, &high);
    const float eye[4] = {g_fx.view[3], g_fx.view[11], sea_y - g_fx.view[7], high};
    const GLint unit = kMaskUnit;
    g.ProgramUniform4fv(w.p, w.at, 1, eye);
    g.ProgramUniform4fv(w.p, w.masko, 1, s.mask_o);
    g.ProgramUniform1iv(w.p, w.mask, 1, &unit);
    g.ActiveTexture(GL_TEXTURE0 + kMaskUnit);
    g.BindTexture(GL_TEXTURE_2D, s.mask);
    g.BindVertexArray(s.vao);
    const GLuint q = w.query[w.turn = (w.turn + 1) & 3];
    w.Begin(0x8C2F /*GL_ANY_SAMPLES_PASSED*/, q);
    g.DrawArraysInstanced(0x0005 /*GL_TRIANGLE_STRIP*/, 0, 4, 1);
    w.End(0x8C2F);
    w.out[w.turn] = true;
    st_depth_mask(true);
    st_blend_func(src, dst);
    st_enable(GL_BLEND, false);
    w.If(q, 0x8E13 /*GL_QUERY_WAIT: the card waits, not we*/);
    return true;
}

// Once a frame, at the first blended draw after the world (rock.cpp hk_draw_elements).
void draw(unsigned long long frame) {
    if (s.drawn == frame) return;
    s.drawn = frame;
    if (!active(frame) || !build() || !spectra_ready() || !mask_ready()) return;
    if (city::under_town) { s.shown = frame; return; }    // (nor the sea; the old one stays left out)
    gp_mark(GP_WATER);
    GLint prog = 0, vao = 0, active_unit = 0, buf = 0;
    g.GetIntegerv(0x8B8D /*GL_CURRENT_PROGRAM*/, &prog);
    g.GetIntegerv(GL_VERTEX_ARRAY_BINDING_, &vao);
    g.GetIntegerv(GL_ACTIVE_TEXTURE, &active_unit);
    g.GetIntegerv(0x8894 /*GL_ARRAY_BUFFER_BINDING*/, &buf);
    const GlState& t = st();
    const bool blend = t.blend, cull = t.cull, depth_write = t.depth_write;
    const GLboolean depth_test = g.IsEnabled(GL_DEPTH_TEST_);
    const bool copy = scene_copy();
    if (blend) st_enable(GL_BLEND, false);
    if (cull) st_enable(GL_CULL_FACE, false);
    if (!depth_write) st_depth_mask(true);
    if (!depth_test) g.Enable(GL_DEPTH_TEST_);
    const Atmos* at = atmos_of(0);
    const bool only_if = sight_begin((at && at->sea_y != 0.f ? at->sea_y : 5120.f) - (std::max)(0.f, tide::now()) * 434.f);
    if (!only_if || sight.hidden < 8) simulate();
    lens(frame);
    if (copy && !murk::lens.in) sink();                       // (from beneath, what lies on the bed is what one came to see)
    surface(copy);
    if (only_if) sight.EndIf();
    if (!depth_test) g.Disable(GL_DEPTH_TEST_);
    if (!depth_write) st_depth_mask(false);
    if (cull) st_enable(GL_CULL_FACE, true);
    if (blend) st_enable(GL_BLEND, true);
    g.BindVertexArray(static_cast<GLuint>(vao));
    g.BindBuffer(0x8892, static_cast<GLuint>(buf));
    g.UseProgram(static_cast<GLuint>(prog));
    g.ActiveTexture(static_cast<GLenum>(active_unit));
    gp_done();
    s.shown = frame;
}

bool shown(unsigned long long frame) { return s.shown == frame; }
// In the streets the town stands before the sea. Drawn first, as it was, the sea was always "in the picture" and worked out for nothing; so it
// waits for the town's walls (city::View::behind) and is asked for then. late: the picture in which it waits.
unsigned long long late = kNever;
void turn(unsigned long long frame) {
    if (s.drawn == frame || late == frame) return;
    if (s.shown + 1 == frame && city_pass::stands(frame)) { late = frame; return; }
    card::part(card::Sea); draw(frame); card::part(card::None);
}
void behind() {
    const auto frame = frame_id();
    if (late != frame) return;
    late = kNever;
    const GlState was = g_st;                      // the town changes what the hooks have noted, and puts it back itself
    st_read();
    g_sc.copied = kNever;                          // (a copy from before the town stood has no sand in it to be seen through the water)
    card::part(card::Sea); draw(frame); card::part(card::None);
    g_st = was;
}
// the old sea's draws, left out while this one is drawn
bool hides(unsigned long long frame, GLsizei count, const void* idx) {
    if (s.shown != frame && late != frame) return false;
    const uint64_t key = (static_cast<uint64_t>(reinterpret_cast<uintptr_t>(idx)) << 32) | static_cast<uint32_t>(count);
    return std::binary_search(g_level.sea_draws.begin(), g_level.sea_draws.end(), key);
}
// After the frame (SwapBuffers): the camera reaches past the horizon while the sea is drawn.
void frame_end(unsigned long long frame) { g_ocean_far = s.shown == frame || s.shown + 1 == frame ? kFar : 0.f; }
}   // namespace ocean
