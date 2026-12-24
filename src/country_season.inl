// The year in the country (included by rock.cpp after city_pass.inl): trees, hedges, corn and verges wear another picture
// as the days go by. GYM.LND says which picture of the level looks like which file from which day on (country_floor.h,
// Season; laras_home/shire/paint.py, YEAR); the file's bytes are laid over the picture's place in the game's own texture
// array, one picture a frame. Without such a list, or without the files, it is June for ever.
namespace country_season {
struct State {
    unsigned serial = ~0u, level = ~0u;
    GLuint atlas = 0;
    int day = -1, wait = 0;
    std::vector<country::Season> list;
    std::vector<std::pair<int, int>> wears;              // picture, file
    std::vector<std::pair<int, int>> next;
    unsigned long long looked = kNever;
    unsigned done = 0;
};
State s;

bool lay(int picture, int file) {
    static const auto sub = reinterpret_cast<void(APIENTRY*)(GLenum, GLint, GLint, GLint, GLint, GLsizei, GLsizei, GLsizei, GLenum, GLsizei, const void*)>(city_pass::gl_proc("glCompressedTexSubImage3D"));
    static const auto ask = reinterpret_cast<void(APIENTRY*)(GLenum, GLint, GLenum, GLint*)>(city_pass::gl_proc("glGetTexLevelParameteriv"));
    const auto it = std::find(g_level.tex_ids.begin(), g_level.tex_ids.end(), uint16_t(picture));
    if (!sub || !ask || it == g_level.tex_ids.end()) return false;
    std::vector<uint8_t> b;
    if (!read_file(std::wstring(module_dir()) + L"\\TEX\\" + std::to_wstring(file) + L".DDS", b) || b.size() != 349588 || memcmp(b.data(), "DDS ", 4)) return false;
    GLint unit = 0, bound = 0, buffer = 0, format = 0, width = 0, depth = 0;
    g.GetIntegerv(GL_ACTIVE_TEXTURE, &unit);
    g.GetIntegerv(0x8C1D, &bound);                       // GL_TEXTURE_BINDING_2D_ARRAY
    g.GetIntegerv(0x88EF, &buffer);                      // GL_PIXEL_UNPACK_BUFFER_BINDING
    if (buffer) g.BindBuffer(0x88EC, 0);
    g.BindTexture(GL_TEXTURE_2D_ARRAY_, s.atlas);
    ask(GL_TEXTURE_2D_ARRAY_, 0, 0x1003, &format);       // internal format, width, depth
    ask(GL_TEXTURE_2D_ARRAY_, 0, 0x1000, &width);
    ask(GL_TEXTURE_2D_ARRAY_, 0, 0x8071, &depth);
    const GLint layer = GLint(it - g_level.tex_ids.begin());
    const bool fits = (format == 0x8E8C || format == 0x8E8D) && width == 512 && layer < depth;      // BC7, as every picture of the level
    size_t at = 148;
    for (GLint m = 0, n = 512; fits && m < 6; ++m, n /= 2) {
        GLint there = 0;
        ask(GL_TEXTURE_2D_ARRAY_, m, 0x1000, &there);
        const GLsizei bytes = GLsizei(n) * n;
        if (there == n) sub(GL_TEXTURE_2D_ARRAY_, m, 0, 0, layer, n, n, 1, GLenum(format), bytes, b.data() + at);
        at += size_t(bytes);
    }
    g.BindTexture(GL_TEXTURE_2D_ARRAY_, GLuint(bound));
    if (buffer) g.BindBuffer(0x88EC, GLuint(buffer));
    if (!fits) log("country: the level's pictures are not what the seasons expect (format %x, %d wide, %d of them)", format, width, depth);
    return fits;
}
// Every frame with Lara's Home on it, render thread.
void tick(unsigned long long frame) {
    if (s.looked == frame || !g_level.ok || g_level.number != 0) return;
    s.looked = frame;
    const GLuint atlas = distance_view::state.atlas;
    const unsigned serial = country::field_serial();
    if (!atlas) return;
    if (serial != s.serial || g_land_level != s.level || atlas != s.atlas) {
        s.serial = serial; s.level = g_land_level; s.atlas = atlas;
        s.list = country::seasons(country::field());
        s.wears.clear(); s.next.clear();
        s.day = -1; s.wait = 45;                         // the game may still be bringing its own
    }
    if (s.list.empty() || s.wait-- > 0) return;
    s.wait = 0;
    if (const int today = year::today(); today != s.day) {
        s.day = today;
        s.next.clear();
        int last = -1;
        for (const auto& q : s.list) {
            if (q.picture == last) continue;
            last = q.picture;
            const int file = country::season_file(s.list, q.picture, today);
            const auto w = std::find_if(s.wears.begin(), s.wears.end(), [&](const auto& p) { return p.first == q.picture; });
            if ((w == s.wears.end() ? int(q.picture) : w->second) != file) s.next.push_back({int(q.picture), file});
        }
        s.done = 0;
    }
    if (s.next.empty()) return;
    const auto q = s.next.back();
    s.next.pop_back();
    if (lay(q.first, q.second)) {
        ++s.done;
        const auto w = std::find_if(s.wears.begin(), s.wears.end(), [&](const auto& p) { return p.first == q.first; });
        if (w == s.wears.end()) s.wears.push_back(q); else w->second = q.second;
    }
    if (s.next.empty()) log("country: day %d, %u pictures changed", s.day, s.done);
}
} // namespace country_season
