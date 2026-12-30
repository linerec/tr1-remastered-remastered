// Part of city_gl.cpp. While she is under the town, what is heavy of it is neither on the card nor in memory: its corners, its triangles,
// the pictures of its shops. Its clock, its people and its floors go on. Coming up, a thread reads the file once more and the
// pictures of the way up take it to the card a little at a time.
struct Again {
    std::vector<uint8_t> corners, art;
    std::vector<uint32_t> index;
    std::vector<Range> range, distant;
    bool ok = false;
};
std::atomic<bool> g_on_card{true};

std::unique_ptr<Again> read_again() {                        // its own thread; the town's file stays open until it is done (close())
    auto a = std::make_unique<Again>();
    const auto from = [](const std::wstring& path, uint64_t at, void* to, size_t n) {
        FILE* f = nullptr;
        if (_wfopen_s(&f, path.c_str(), L"rb") || !f) return false;
        const bool ok = !_fseeki64(f, int64_t(at), SEEK_SET) && fread(to, 1, n, f) == n;
        fclose(f);
        return ok;
    };
    a->corners.resize(size_t(st.heavy[0]));
    std::vector<uint32_t> ix(size_t(st.heavy[1] / 4));
    if (!from(st.path, st.from[0], a->corners.data(), a->corners.size()) || !from(st.path, st.from[1], ix.data(), ix.size() * 4)) return a;
    size_t nm = 0, nt = 0;
    const Mesh* m = st.file.get<Mesh>("MESH", nm);
    const Mat* mt = st.file.get<Mat>("MTAB", nt);
    sort_triangles(m, nm, ix.data(), reinterpret_cast<const Vertex*>(a->corners.data()), mt, nt, a->index, a->range, a->distant);
    if (st.art_size) {
        a->art.resize(size_t(st.art_size));
        if (!from(st.art_path, 32, a->art.data(), a->art.size())) a->art.clear();
    }
    a->ok = a->index.size() * 4 == st.index_size;
    return a;
}
void put_away() {
    const GLuint b[] = {st.vb, st.ib}, t[] = {st.art, st.dirt};
    gl.DeleteBuffers(2, b);
    gl.DeleteTextures(2, t);
    st.vb = st.ib = st.art = st.dirt = 0;
    gl.BindTextureUnit(79, 0);
    gl.BindTextureUnit(80, 0);
    st.heavy_there = false;
    g_on_card = false;
}
void lay_out() {                                             // room on the card, and the way there
    Again& a = *st.again;
    st.vb = buffer(nullptr, a.corners.size());
    st.ib = buffer(nullptr, a.index.size() * 4);
    for (GLuint v : st.vao) { gl.VertexArrayVertexBuffer(v, 0, st.vb, 0, sizeof(Vertex)); gl.VertexArrayElementBuffer(v, st.ib); }
    st.haul.clear();
    Crate c;
    c.id = st.vb; c.from = a.corners.data(); c.size = a.corners.size();
    st.haul.add(c);
    c.id = st.ib; c.from = reinterpret_cast<const uint8_t*>(a.index.data()); c.size = a.index.size() * 4;
    st.haul.add(c);
    if (a.art.empty()) return;
    size_t at = 0;
    for (int i = 0; i < 2; ++i) {
        GLuint& t = i ? st.dirt : st.art;
        const GLenum format = i ? 0x8E8C : 0x8E8D;
        art_room(t, st.art_layers[i], format);
        size_t n = 0;
        for (int m = 0; m < kArtMips; ++m) { const size_t w = size_t(((std::max)(1, kArtSide >> m) + 3) / 4); n += w * w * 16 * st.art_layers[i]; }
        Crate p;
        p.id = t; p.kind = Crate::Layers; p.format = format; p.side = kArtSide; p.layers = int(st.art_layers[i]); p.mips = kArtMips;
        p.from = a.art.data() + at; p.size = n;
        if (at + n > a.art.size()) break;
        st.haul.add(p);
        at += n;
    }
}
// `most` bytes nearer to being drawable. true: it is.
bool bring_back(size_t most) {
    if (st.heavy_there) return true;
    if (!st.again) {
        if (!st.reading.valid()) st.reading = std::async(std::launch::async, read_again);
        const bool now = most == ~size_t(0);
        if (!now && st.reading.wait_for(std::chrono::seconds(0)) != std::future_status::ready) return false;
        st.again = st.reading.get();
        if (!st.again->ok) {
            log("city: %ls cannot be read again; it stays dark", st.path.c_str());
            st.again.reset();
            return false;
        }
        lay_out();
    }
    if (!st.haul.step(gl, most)) return false;
    st.range.swap(st.again->range);
    st.distant.swap(st.again->distant);
    st.again.reset();
    st.haul.clear();
    for (bool& there : st.casc_there) there = false;
    st.over_there = false;
    st.heavy_there = true;
    g_on_card = true;
    return true;
}
