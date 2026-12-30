// Part of city_rooms_gl.cpp. What a file of rooms has for the card: corners, pictures, light. The houses of the town are one set of it
// (rooms.trr), what lies under the town another (deep.trr, deep_split.py). Of the two only the one she is in stays on the card, and both
// while she is on the way between them.
struct Heavy {
    GLuint vb = 0, ib = 0, vao = 0, light = 0, sheets = 0, tiles = 0, round = 0;
    bool there = false;                                      // all of it is on the card
    int idle = 0;                                            // pictures since it was last wanted
    std::future<std::shared_ptr<rooms::File>> reading;
    std::shared_ptr<rooms::File> file;                       // read, and on its way
    Haul haul;
};
Heavy heavy[2];
std::wstring heavy_path[2];
uint32_t heavy_size[3] = {};                                 // of deep.trr: rooms, corners, triangles' corners; as rooms.trr says
std::atomic<bool> heavy_there[2], two_sets{false};
int now_ = 0;                                                // the set that is drawn
std::vector<int> twin;                                       // by model: the one like it in deep.trr, -1 none

bool deep_at(int room) { size_t n = 0; const auto* p = st.file.get<rooms::Plan>("PLAN", n); return p && room >= 0 && size_t(room) < n && p[room].deep; }
void lay_out(Heavy& h, const rooms::File& f) {
    h.haul.clear();
    Crate c;
    size_t n = 0;
    c.from = f.get<uint8_t>("VERT", c.size); c.id = h.vb = buffer(nullptr, c.size, STATIC);
    h.haul.add(c);
    c.from = f.get<uint8_t>("INDX", c.size); c.id = h.ib = buffer(nullptr, c.size, STATIC);
    h.haul.add(c);
    h.vao = corners(h.vb, h.ib);
    const auto layers = [&](GLuint& t, const char* tag, GLenum format, int side, int count, int mips) {
        t = blocks(format, side, count, mips, nullptr, 0);
        Crate q;
        q.kind = Crate::Layers; q.id = t; q.format = format; q.unit = format == SRGB_BC1 ? 8 : 16;
        q.side = side; q.layers = count; q.mips = mips;
        q.from = f.get<uint8_t>(tag, q.size);
        h.haul.add(q);
    };
    f.get<uint8_t>("LGHT", n);
    const int lit = (std::min)(int(f.rooms), int(n / (size_t(f.side) * f.side * 2)));      // rooms.trr names those of deep.trr too, without their light
    layers(h.light, "LGHT", BC6, int(f.side), lit * 2, 1);
    for (GLenum e : {0x2802u, 0x2803u}) gl.TextureParameteri(h.light, e, 0x812F);
    layers(h.sheets, "SHEE", SRGB_BC7, 1024, int(f.sheets), 8);
    f.get<uint8_t>("TILE", n);
    layers(h.tiles, "TILE", n > size_t(f.tiles) * 300000 ? SRGB_BC7 : SRGB_BC1, 512, int(f.tiles), 10);
    for (GLuint t : {h.sheets, h.tiles}) gl.TextureParameterf(t, 0x84FE, 8.f);
    // The round pictures: room by room, by lamps and by day, mip by mip, six faces each.
    Crate q;
    q.kind = Crate::Round; q.format = BC6; q.side = int(f.cube); q.layers = lit * 2;
    q.mips = 1;
    while (q.side >> q.mips >= 4) ++q.mips;
    gl.CreateTextures(0x9009, 1, &h.round);
    gl.TextureStorage3D(h.round, q.mips, BC6, q.side, q.side, q.layers * 6);
    gl.TextureParameteri(h.round, 0x2801, 0x2703);
    gl.TextureParameteri(h.round, 0x2800, 0x2601);
    gl.TextureParameteri(h.round, 0x884F, 1);                // across the edges of the faces, whoever samples it
    gl.Enable(0x884F);
    gl.GetError();
    q.id = h.round;
    q.from = f.get<uint8_t>("CUBE", q.size);
    h.haul.add(q);
}
void let_go(int k) {
    Heavy& h = heavy[k];
    if (h.reading.valid()) h.reading.wait();
    if (gl.DeleteBuffers) {
        const GLuint b[] = {h.vb, h.ib}, t[] = {h.light, h.sheets, h.tiles, h.round};
        gl.DeleteBuffers(2, b);
        gl.DeleteTextures(4, t);
        gl.DeleteVertexArrays(1, &h.vao);
    }
    h = Heavy();
    heavy_there[k] = false;
}
// So many bytes nearer to being drawable. true: it is.
bool fetch(int k, size_t most) {
    Heavy& h = heavy[k];
    if (h.there) return true;
    if (heavy_path[k].empty()) return false;
    if (!h.file) {
        if (!h.reading.valid())
            h.reading = std::async(std::launch::async, [path = heavy_path[k]] {
                auto f = std::make_shared<rooms::File>();
                std::string why;
                if (!f->load(path.c_str(), why)) { log("rooms: %ls: %s", path.c_str(), why.c_str()); f.reset(); }
                return f;
            });
        if (most != ~size_t(0) && h.reading.wait_for(std::chrono::seconds(0)) != std::future_status::ready) return false;
        h.file = h.reading.get();
        size_t nv = 0, ni = 0;
        if (h.file && k) { h.file->get<rooms::Vertex>("VERT", nv); h.file->get<uint32_t>("INDX", ni); }
        if (!h.file || (k && (h.file->rooms != heavy_size[0] || nv != heavy_size[1] || ni != heavy_size[2]))) {
            if (h.file) log("rooms: deep.trr is of another run than rooms.trr");
            h.file.reset();
            heavy_path[k].clear();
            return false;
        }
        lay_out(h, *h.file);
    }
    if (!h.haul.step(gl, most)) return false;
    h.haul.clear();
    h.file.reset();
    return heavy_there[k] = h.there = true;
}
