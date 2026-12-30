// A second fog copy just for skinned draws in the town. Its failure leaves the first copy in service.
namespace town_actor {
bool on = true;
city::Soles feet, drawn;
unsigned long long last = kNever;
bool here() {
    return on && g_level.ok && g_level.number == 0 && !images::peeking() && city::ready() && city::her_light()[3] > .5f;
}
bool locate(GLuint p, Prog& m) {
    static GLuint(RK_API* block)(GLuint,const char*) = nullptr;
    static void(RK_API* bind)(GLuint,GLuint,GLuint) = nullptr;
    if ((!block && !load(block,"glGetUniformBlockIndex")) || (!bind && !load(bind,"glUniformBlockBinding"))) return false;
    const GLuint frame = block(m.q,"Frame");
    const GLint sky = g.GetUniformLocation(m.q,"tSky"), shadow = g.GetUniformLocation(m.q,"tShadow");
    m.joints = g.GetUniformLocation(p,"uJoints[0]");
    m.origin = g.GetUniformLocation(m.q,"uCityOrigin");
    m.lamps = g.GetUniformLocation(m.q,"uCityLamp[0]");
    const GLint points = g.GetUniformLocation(m.q,"tBounce[0]");
    if (frame == ~0u || points < 0 || sky < 0 || shadow < 0 || m.joints < 0 || m.origin < 0 || m.lamps < 0 || m.home.glow < 0) return false;
    bind(m.q,frame,8);
    const GLint a = 50, b = 51;
    g.ProgramUniform1iv(m.q,sky,1,&a);
    g.ProgramUniform1iv(m.q,shadow,1,&b);
    const GLint six[6] = {73,74,75,76,77,78};
    g.ProgramUniform1iv(m.q,points,6,six);
    return true;
}
void begin(GLuint p, Swap& s) {
    s.town = std::make_unique<Swap>();
    build_fog_copy(p,*s.town,false,true);
}
void finish(GLuint p, Swap& t) {
    if (t.pending && build_done(t) && finish_build(p,t) && !locate(p,t.m)) {
        drop_swap(t);
        t.m.q = 0;
    }
}
// Before anybody asks: a gun's program that was first made when she drew it held the picture for .15 s, the one of its first shot again.
// Once a picture, from the title on; one is begun at a time. How many are not done yet, and of these not from the cache.
int ahead(int& fresh) {
    int left = 0;
    if (!on || !g_fog_on) return 0;
    bool begun = false;
    for (auto& [p, s] : g_swaps) {
        if (!s.skinned || !s.m.q) continue;
        if (!s.town) {
            if (begun) { ++left; continue; }
            begun = true;
            begin(p,s);
        }
        finish(p,*s.town);
        if (s.town->pending) { ++left; fresh += !s.town->cached_q; }
    }
    return left;
}
Swap& choose(GLuint p, Swap& s) {
    float at[4];
    if (here() && city::actor_maps(at)) {
        if (!s.town) begin(p,s);
        Swap& t = *s.town;
        finish(p,t);
        if (t.m.q) {
            s.m.sync = true;
            at[3]=fight::on_her.load(); // BODY: only the skinned city program
            g.ProgramUniform4fv(t.m.q,t.m.origin,1,at);
            return t;
        }
    }
    if (s.town) s.town->m.sync = true;
    return s;
}

// A person has two low joints and a four-footed beast can have four. The other entries in a short palette
// can be empty, or still be of the previous draw. Only take joints near this root, below the body.
void soles(const float* pose, int count, const float* view, unsigned long long frame) {
    if (frame-last > 1) feet.count = 0;
    last = frame;
    int low[4] = {}, n = 0;
    for (int i = 1; i < count; ++i) {
        const float* a = pose+12*i;
        const float x = a[3]-pose[3], y = a[7]-pose[7], z = a[11]-pose[11];
        const float scale = a[0]*a[0]+a[1]*a[1]+a[2]*a[2];
        if (!(y >= 36 && y <= 880 && x*x+z*z < 820*820 && scale > .1f && scale < 4.f)) continue;
        int j = n;
        while (j && a[7] > pose[12*low[j-1]+7]) {
            if (j < 4) low[j] = low[j-1];
            --j;
        }
        if (j < 4) { low[j] = i; if (n < 4) ++n; }
    }
    for (int i = 0; i < n && feet.count < city::Soles::limit; ++i) {
        const float* a = pose+12*low[i];
        if (a[7] < pose[12*low[0]+7]-145) break;
        const float x = view[3]+a[3], y = view[7]+a[7], z = view[11]+a[11];
        bool seen = false;
        for (int j = 0; j < feet.count; ++j) {
            const float* b = feet.end[j][0];
            if (fabsf(x-b[0]) < 42 && fabsf(z-b[2]) < 42 && fabsf(y-b[1]) < 160) seen = true;
        }
        if (seen) continue;
        auto& pair = feet.end[feet.count++];
        const float size = (std::min)(1.f,(a[7]-pose[7])/310.f);
        pair[0][0] = x; pair[0][1] = y+68*size; pair[0][2] = z;
        for (int k = 0; k < 3; ++k) pair[1][k] = pair[0][k]+a[4*k+2]*78*size;
    }
}
// The view and the joints may be set in either order. Look at them together at the first draw.
struct Palette {
    GLuint program = 0;
    int n = 0;
    float rows[96*4];
} palette;
void joints(const Prog& m, const float* rows, int n) {
    palette.program = m.q;
    palette.n = (std::min)(n,96);
    memcpy(palette.rows,rows,size_t(palette.n)*4*sizeof(float));
}
void pose(Prog& m) {
    if (palette.program != m.q) return;
    palette.program = 0;
    const float* rows = palette.rows;
    if ((m.c_mask & 7) != 7) return;
    const float at[3] = {m.c_view[3]+rows[3],m.c_view[7]+rows[7],m.c_view[11]+rows[11]};
    if (at[2] <= 499712.f) return;
    if (city::her_light()[3] > 1.5f) {
        g.ProgramUniform4fv(m.q,m.lamps,1,city::her_lean());
    } else if (home_night::light.lamps > .01f) {
        float lamps[8][4];
        city::actor_lamps(at,lamps);
        g.ProgramUniform4fv(m.q,m.lamps,8,lamps[0]);
    }
    soles(rows,palette.n/3,m.c_view,frame_id());
}
void ground(const city::View& v) {
    // A draw after the town contributes to the next picture.
    if (frame_id()-last > 1) feet.count = 0;
    city::actor_feet(v,here() ? &feet : nullptr);
    drawn = feet;
    feet.count = 0;
}
// Do not suppress other multiplied surfaces, or a blob for which no replacement was drawn.
bool replaces(const float* p) {
    if (city::by_her_feet(p)) return true;
    for (const auto* list : {&feet,&drawn})
        for (int i = 0; i < list->count; ++i) {
            const float* a = list->end[i][0];
            if (fabsf(p[0]-a[0]) < 420 && fabsf(p[1]-a[1]) < 320 && fabsf(p[2]-a[2]) < 420) return true;
        }
    return false;
}
}
