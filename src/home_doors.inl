// The house's two doors in the picture (house_doors.h). Included by rock.cpp.
//
// Their triangles are the room's own kind of vertices, so whatever the game or the mod draws a room with draws them as
// well: right after the draw of the room's walls, in every pass that draws those, the same call comes once more with the
// door's vertices in place of the level's. The leaves that the level has standing open for ever before the front door are
// left out of the room's draw.
namespace house {
struct Shape {
    GLuint vao = 0, vertices = 0, elements = 0;
    GLint game = -1;                // the vertex array it was laid out after
    unsigned level = 0;
    float share = -1;
    GLsizei count = 0;
};
Shape shape[doors::kShapes];
bool busy = false, off = false;

int which(GLsizei count, GLenum type, const void* idx) {
    if (type != GL_UNSIGNED_INT || off) return -1;
    const uint64_t key = (static_cast<uint64_t>(reinterpret_cast<uintptr_t>(idx)) << 32) | static_cast<uint32_t>(count);
    for (int d = 0; d < doors::kShapes; ++d) if (g_level.house[d].key == key && key) return d;
    return -1;
}

// The game's own layout of a vertex, read off the vertex array that is bound for the room.
bool lay_out(Shape& s, GLint game) {
    if (s.vao && s.game == game && s.level == g_land_level) return true;
    if (!g.GetVertexAttribiv || !g.GetVertexAttribPointerv || !g.GenVertexArrays || !g.GenBuffers || !game) { off = true; return false; }
    struct Attribute { GLint on, size, type, unit, stride, whole; uintptr_t at; } a[16];
    uintptr_t base = ~uintptr_t(0);
    bool fits = true;
    for (GLuint i = 0; i < 16; ++i) {
        g.GetVertexAttribiv(i, 0x8622, &a[i].on);
        if (!a[i].on) continue;
        g.GetVertexAttribiv(i, 0x8623, &a[i].size); g.GetVertexAttribiv(i, 0x8625, &a[i].type); g.GetVertexAttribiv(i, 0x886A, &a[i].unit);
        g.GetVertexAttribiv(i, 0x8624, &a[i].stride); g.GetVertexAttribiv(i, 0x88FD, &a[i].whole);
        void* p = nullptr;
        g.GetVertexAttribPointerv(i, 0x8645, &p);
        a[i].at = reinterpret_cast<uintptr_t>(p);
        base = (std::min)(base, a[i].at);
        fits = fits && a[i].stride == sizeof(doors::Vertex) && (!a[i].whole || g.VertexAttribIPointer);
    }
    for (GLuint i = 0; i < 16 && fits; ++i) if (a[i].on) fits = a[i].at - base < sizeof(doors::Vertex);
    if (!fits || base == ~uintptr_t(0)) { off = true; log("Home: the rooms' vertices are laid out in another way: no doors"); return false; }
    if (!s.vao) { g.GenVertexArrays(1, &s.vao); g.GenBuffers(1, &s.vertices); g.GenBuffers(1, &s.elements); }
    if (!s.vao || !s.vertices || !s.elements) { off = true; return false; }
    g.BindVertexArray(s.vao);
    g.BindBuffer(0x8892, s.vertices);
    g.BindBuffer(0x8893, s.elements);
    for (GLuint i = 0; i < 16; ++i) if (a[i].on) {
        const void* at = reinterpret_cast<const void*>(a[i].at - base);
        if (a[i].whole) g.VertexAttribIPointer(i, a[i].size, GLenum(a[i].type), a[i].stride, at);
        else g.VertexAttribPointer(i, a[i].size, GLenum(a[i].type), GLboolean(a[i].unit != 0), a[i].stride, at);
        g.EnableVertexAttribArray(i);
    }
    s.game = game; s.level = g_land_level; s.share = -1; s.count = 0;
    return true;
}

bool fill(int d, Shape& s) {
    const float part = g_base ? (std::min)(1.f, (std::max)(0.f, float(*reinterpret_cast<const int32_t*>(g_base + tr1::RVA_FRAME_FRAC)) / 256.f)) : 1.f;
    const float share = d < doors::kDoors ? doors::shown().at(d, part) : 0.f;
    if (s.share == share && s.count) return true;
    const size_t room = size_t(doors::kRoom[d]);
    if (room >= g_level.fog_rooms.size()) return false;
    uint16_t layer[doors::kPictures];
    for (int k = 0; k < doors::kPictures; ++k) {
        const auto it = std::find(g_level.tex_ids.begin() + 1, g_level.tex_ids.end(), doors::kIds[k]);
        layer[k] = it == g_level.tex_ids.end() ? uint16_t(0) : uint16_t(it - g_level.tex_ids.begin());
    }
    static std::vector<doors::Vertex> v;
    static std::vector<uint32_t> order;
    doors::write(d, share, g_level.fog_rooms[room].rx, g_level.fog_rooms[room].rz, layer, v);
    if (v.empty()) return false;
    g.BindBuffer(0x8892, s.vertices);
    g.BufferData(0x8892, ptrdiff_t(v.size() * sizeof v[0]), v.data(), 0x88E8);
    if (s.count != GLsizei(v.size())) {
        order.resize(v.size());
        for (size_t i = 0; i < order.size(); ++i) order[i] = uint32_t(i);
        g.BufferData(0x8893, ptrdiff_t(order.size() * 4), order.data(), 0x88E4);
        s.count = GLsizei(v.size());
        log("Home: door %d: %zu triangles, pictures in layers %u %u %u %u %u %u", d, v.size() / 3, layer[0], layer[1], layer[2], layer[3], layer[4], layer[5]);
    }
    s.share = share;
    return true;
}

// `again`: the draw as it would have been.
void draw(int d, GLenum mode, GLsizei count, GLenum type, const void* idx, void(RK_API* again)(GLenum, GLsizei, GLenum, const void*)) {
    busy = true;
    GLint game = 0, buffer = 0;
    g.GetIntegerv(GL_VERTEX_ARRAY_BINDING_, &game);
    g.GetIntegerv(0x8894, &buffer);
    Shape& s = shape[d];
    const bool ready = lay_out(s, game) && (g.BindVertexArray(s.vao), fill(d, s));
    g.BindVertexArray(GLuint(game));
    g.BindBuffer(0x8892, GLuint(buffer));
    const auto& h = g_level.house[d];
    if (ready && h.cut1 > h.cut0) {                                 // the room without the leaves that stand open in it
        if (h.cut0) again(mode, GLsizei(h.cut0), type, idx);
        if (GLsizei(h.cut1) < count) again(mode, count - GLsizei(h.cut1), type, reinterpret_cast<const void*>(reinterpret_cast<uintptr_t>(idx) + h.cut1 * 4u));
    } else again(mode, count, type, idx);
    if (ready) {
        g.BindVertexArray(s.vao);
        again(mode, s.count, GL_UNSIGNED_INT, nullptr);
        g.BindVertexArray(GLuint(game));
    }
    busy = false;
}
} // namespace house
