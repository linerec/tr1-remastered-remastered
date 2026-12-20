// Included from editor.cpp. The level remains immutable: edit operations address the
// original scenery recipe. Only scenery.py bakes a new level. Coordinates are TR units.
namespace placement {

struct Edit {
    std::string op;
    int index = -1, room = -1, x = 0, y = 0, z = 0, turn = 0;
};
struct Vertex { int16_t x, y, z; };
static_assert(sizeof(Vertex) == 6, "preview vertex size");

struct Draft {
    std::vector<Edit> edits, redo;
    std::vector<int> palette;
    std::vector<Scen> library;  // kept out of picking, region requests and world overlays
    std::string digest;
    std::vector<Vertex> mesh;
    std::wstring path;
    Edit active;
    bool ready = false, valid = false, grid = false;
    int palette_pos = 0;
} d;

bool active() { return d.active.index >= 0 && g_level == 0; }

void cancel() {
    d.active = {};
    d.mesh.clear();
    d.valid = false;
}

const Scen& entry(int index) {
    return size_t(index) < g_scen.size() ? g_scen[index] : d.library[size_t(index) - g_scen.size()];
}

void load_library() {
    FILE* f = nullptr;
    if (_wfopen_s(&f, (g_dir + L"\\library.tsv").c_str(), L"rb") || !f) return;
    char line[1024] = {}, digest[65] = {};
    if (fgets(line, sizeof line, f) && sscanf_s(line, "# LIB1 %64[0-9a-f]", digest, 65u) == 1 &&
        strlen(digest) == 64) d.digest = digest;
    while (!d.digest.empty() && d.library.size() < 10000 && fgets(line, sizeof line, f)) {
        Scen s;
        char group[96] = {}, key[161] = {}, label[600] = {};
        if (sscanf_s(line, "%95s %160[0-9a-zA-Z:@._-] %d %d %lf %lf %lf %lf %lf %lf %599[^\r\n]",
                     group, 96u, key, 161u, &s.offset, &s.vertices, &s.box[0], &s.box[1], &s.box[2],
                     &s.box[3], &s.box[4], &s.box[5], label, 600u) != 11 || !strchr(key, '@') ||
            s.offset < 68 || s.vertices <= 0 || s.vertices > 450000 || s.vertices % 3) continue;
        s.library_key = key;
        s.asset = s.library_key.substr(0, s.library_key.find('@'));
        s.group = group;
        s.label = wide(label);
        d.palette.push_back(int(g_scen.size() + d.library.size()));
        d.library.push_back(std::move(s));
    }
    fclose(f);
    log("editor: %zu catalog entries", d.library.size());
}

bool editable(int index) {
    if (index < 0 || size_t(index) >= g_scen.size() + d.library.size()) return false;
    if (size_t(index) >= g_scen.size()) return true;
    const Scen& s = g_scen[index];
    return s.source >= 0 && s.hd_only && s.offset >= 68 && s.vertices > 0 &&
           s.vertices <= 450000 && s.vertices % 3 == 0;
}

std::string encode(const std::vector<Edit>& edits) {
    std::string json = "{\"version\":1,\"base\":\"" + g_recipe + "\",\"edits\":[\n";
    for (const auto& e : edits) {
        if (&e != &edits.front()) json += ",\n";
        const Scen& s = entry(e.index);
        const auto source = s.library_key.empty() ? std::to_string(s.source) : jstr(s.library_key);
        json += fmt("{\"op\":\"%s\",\"source\":%s,\"room\":%d,\"x\":%d,\"y\":%d,\"z\":%d,\"turn\":%d}",
                    e.op.c_str(), source.c_str(), e.room, e.x, e.y, e.z, e.turn);
    }
    return json + "\n]}\n";
}

// Parse only the canonical file this editor wrote. Never overwrite an unknown draft.
bool restore(const std::string& data) {
    std::vector<Edit> edits;
    for (size_t i = data.find('\n'); i != std::string::npos && i + 1 < data.size(); i = data.find('\n', i + 1)) {
        if (data[i + 1] != '{') break;
        Edit e;
        char op[8] = {};
        int source = -1;
        if (edits.size() >= 512) return false;
        char key[161] = {};
        if (sscanf_s(data.c_str() + i + 1, "{\"op\":\"copy\",\"source\":\"%160[0-9a-zA-Z:@._-]\",\"room\":%d,\"x\":%d,\"y\":%d,\"z\":%d,\"turn\":%d}",
                     key, 161u, &e.room, &e.x, &e.y, &e.z, &e.turn) == 6) {
            const auto it = std::find_if(d.library.begin(), d.library.end(), [&](const Scen& s) { return s.library_key == key; });
            if (it == d.library.end()) return false;
            e.op = "copy";
            e.index = int(g_scen.size()) + int(it - d.library.begin());
        } else {
            if (sscanf_s(data.c_str() + i + 1, "{\"op\":\"%7[a-z]\",\"source\":%d,\"room\":%d,\"x\":%d,\"y\":%d,\"z\":%d,\"turn\":%d}",
                         op, 8u, &source, &e.room, &e.x, &e.y, &e.z, &e.turn) != 7) return false;
            e.op = op;
            const auto it = std::find_if(g_scen.begin(), g_scen.end(), [source](const Scen& s) { return s.source == source; });
            if (it == g_scen.end()) return false;
            e.index = int(it - g_scen.begin());
        }
        if (!editable(e.index) || (e.op != "move" && e.op != "copy" && e.op != "detach") ||
            !room_at(e.room) || e.turn < 0 || e.turn >= 360 || e.y <= -32767 || e.y >= 32767 ||
            e.x < -1000000 || e.x > 1000000 || e.z < -1000000 || e.z > 1000000) return false;
        edits.push_back(e);
    }
    if (data != encode(edits)) return false;
    d.edits.swap(edits);
    return true;
}

void load() {
    d = {};
    if (g_recipe.empty()) return;
    std::unordered_map<std::string, int> seen;
    for (int i = 0; i < int(g_scen.size()); ++i) {
        if (editable(i) && seen.emplace(g_scen[i].asset, i).second) d.palette.push_back(i);
    }
    load_library();
    d.path = g_dir + L"\\edits-" + wide(g_recipe) + L".json";
    FILE* f = nullptr;
    const errno_t error = _wfopen_s(&f, d.path.c_str(), L"rb");
    if (!error && f) {
        std::string data(192 * 1024, '\0');
        const size_t size = fread(&data[0], 1, data.size(), f);
        const bool good = feof(f) && !ferror(f);
        fclose(f);
        data.resize(size);
        if (!good || !restore(data)) {
            log("editor: invalid placement draft, preserving it read-only");
            set_status(L"\uae30\ub85d\uc744 \uc77d\uc9c0 \ubabb\ud574 \ub36e\uc5b4\uc4f0\uae30\ub97c \ub9c9\uc558\uc5b4\uc694.");
            return;
        }
    } else if (error != ENOENT) {
        return;
    }
    d.ready = !d.palette.empty();
    log("editor: %zu scenery types, restored %zu edits", d.palette.size(), d.edits.size());
}

bool save(std::vector<Edit> next) {
    if (next.size() > 512 || !write_file_atomic(d.path, encode(next))) {
        set_status(L"\uc800\uc7a5 \uc2e4\ud328 \u00b7 \uae30\ub85d \uc6a9\ub7c9\uacfc \ud3f4\ub354\ub97c \ud655\uc778\ud558\uc138\uc694.");
        return false;
    }
    d.edits.swap(next);
    log("editor: saved %zu placement edits", d.edits.size());
    return true;
}

bool history(bool redo) {
    if (g_level != 0 || !d.ready || (redo ? d.redo : d.edits).empty()) return false;
    auto next = d.edits;
    const Edit e = redo ? d.redo.back() : next.back();
    if (redo) next.push_back(e);
    else next.pop_back();
    if (!save(std::move(next))) return false;
    if (redo) d.redo.pop_back();
    else d.redo.push_back(e);
    cancel();
    set_status(redo ? L"\ub2e4\uc2dc \uc801\uc6a9\ud588\uc5b4\uc694." : L"\ub9c8\uc9c0\ub9c9 \ud3b8\uc9d1\uc744 \ucde8\uc18c\ud588\uc5b4\uc694.");
    return true;
}

bool begin(const std::string& op, int index) {
    if (!d.ready || g_level != 0 || !editable(index)) {
        set_status(L"\ud3b8\uc9d1 \uac00\ub2a5\ud55c HD \ud48d\uacbd\uc744 \uac00\ub9ac\ud0a4\uc138\uc694. V\ub85c \ubaa9\ub85d\uc744 \uc5f4 \uc218 \uc788\uc5b4\uc694.");
        return false;
    }
    const Scen& s = entry(index);
    const bool library = !s.library_key.empty();
    if (library && op != "copy") return false;
    std::vector<Vertex> mesh(size_t(s.vertices));
    FILE* f = nullptr;
    if (_wfopen_s(&f, (g_dir + (library ? L"\\library.mesh" : L"\\scenery.mesh")).c_str(), L"rb") || !f) {
        set_status(L"\ubbf8\ub9ac\ubcf4\uae30 \ud30c\uc77c\uc774 \uc5c6\uc5b4\uc694.");
        return false;
    }
    char header[68];
    const bool ok = fread(header, 1, sizeof header, f) == sizeof header &&
        std::string(header, sizeof header) == (library ? "LIB1" + d.digest : "TRP1" + g_recipe) &&
        fseek(f, s.offset, SEEK_SET) == 0 && fread(mesh.data(), sizeof(Vertex), mesh.size(), f) == mesh.size();
    fclose(f);
    if (!ok) {
        set_status(L"\ubbf8\ub9ac\ubcf4\uae30\uc640 \ub808\ubca8 \ubaa9\ub85d\uc774 \ub2ec\ub77c\uc694.");
        return false;
    }
    d.mesh.swap(mesh);
    d.active = {op, index, s.room, iround(s.pos[0]), iround(s.pos[1]), iround(s.pos[2]), 0};
    d.valid = op == "detach";
    g_status.clear();
    log("editor: preview %s source %d, %d vertices %s", op.c_str(), s.source, s.vertices, s.asset.c_str());
    return true;
}

bool browse(int delta) {
    if (g_level != 0 || d.palette.empty()) return false;
    const int n = int(d.palette.size());
    d.palette_pos = (d.palette_pos + n + delta % n) % n;
    return begin("copy", d.palette[d.palette_pos]);
}

bool category(int step) {
    if (d.palette.empty()) return false;
    const int n = int(d.palette.size());
    const auto& group = entry(d.palette[d.palette_pos]).group;
    int pos = d.palette_pos;
    for (int i = 0; i < n; ++i) {
        pos = (pos + n + step) % n;
        if (entry(d.palette[pos]).group != group) break;
    }
    if (step < 0)
        while (pos > 0 && entry(d.palette[pos-1]).group == entry(d.palette[pos]).group) --pos;
    return browse(pos - d.palette_pos);
}

bool target(int px, int py) {
    if (!active()) return false;
    Edit& e = d.active;
    if (e.op == "detach") return true;
    d.valid = false;
    double o[3], v[3];
    pointer_ray(px, py, o, v);
    Pick ground;
    if (!ray_level(o, v, 96 * 1024., &ground) || ground.face != 0) return false;
    const int step = d.grid ? 128 : 1;
    const int x = iround(ground.hit[0] / step) * step;
    const int z = iround(ground.hit[2] / step) * step;
    const auto& r = *room_at(ground.room);
    const int k = sector_of(r, x, z);
    if (k < 0 || r.floor[k] == trmap::kWall || r.pit[k] != trmap::kNoRoom || r.door[k] >= 0) return false;
    const int y = fy_at(r, k, x, z);
    if (!inside(ground.room, x, y - 1, z)) return false;
    // Check the feet, not the canopy. Reject a piece spanning a wall or
    // reaching from the pavement onto a roof before accepting the draft.
    const auto& s = entry(e.index);
    const double a = e.turn * kEdPi / 180., cs = std::cos(a), sn = std::sin(a);
    const double bottom = s.box[3] - s.pos[1];
    double xmin = 1e9, xmax = -1e9, zmin = 1e9, zmax = -1e9;
    for (const auto& p : d.mesh) {
        if (p.y < bottom - 384) continue;
        const double dx = cs*p.x + sn*p.z, dz = cs*p.z - sn*p.x;
        xmin = std::min(xmin, dx); xmax = std::max(xmax, dx);
        zmin = std::min(zmin, dz); zmax = std::max(zmax, dz);
    }
    if (xmax < xmin) return false;
    for (double dx : {xmin, (xmin + xmax) * .5, xmax}) {
        for (double dz : {zmin, (zmin + zmax) * .5, zmax}) {
            const int xx = x + iround(dx), zz = z + iround(dz);
            const int cell = sector_of(r, xx, zz);
            if (cell < 0 || r.floor[cell] == trmap::kWall || r.pit[cell] != trmap::kNoRoom ||
                std::abs(fy_at(r, cell, xx, zz) - y) > 64) return false;
        }
    }
    e.x = x; e.y = y; e.z = z; e.room = ground.room;
    d.valid = true;
    return true;
}

bool confirm(int px, int py) {
    if (!target(px, py)) {
        set_status(L"\ubc14\ub2e5\uc744 \uac00\ub9ac\ucf1c \uc8fc\uc138\uc694.");
        return false;
    }
    auto next = d.edits;
    next.push_back(d.active);
    if (!save(std::move(next))) return false;
    d.redo.clear();
    set_status(L"\ucd08\uc548 \uc800\uc7a5 \uc644\ub8cc \u00b7 \ub2e4\uc2dc \ube4c\ub4dc\ud558\uba74 \ub9f5\uc5d0 \ubc18\uc601\ub3fc\uc694.");
    cancel();
    return true;
}

void turn(int degrees) {
    if (active() && d.active.op != "detach")
        d.active.turn = (d.active.turn + degrees % 360 + 360) % 360;
}

void keys(bool live) {
    if (g_level != 0) return;
    const bool ctrl = key(VK_CONTROL, live);
    const bool z = pressed('Z', live), y = pressed('Y', live);
    if (ctrl && (z || y)) history(y);
    const bool m = pressed('M', live), c = pressed('C', live), b = pressed('B', live);
    if (!ctrl && (m || c || b)) {
        const Pick p = pick_at(g_px.load(), g_py.load());
        begin(m ? "move" : c ? "copy" : "detach", p.kind == kScenery ? p.index : -1);
    }
    if (pressed('V', live) && !ctrl) browse(0);
    const bool left = pressed(VK_OEM_COMMA, live), right = pressed(VK_OEM_PERIOD, live);
    const bool back = pressed(VK_PRIOR, live), forward = pressed(VK_NEXT, live);
    if ((back || forward) && active()) category(forward ? 1 : -1);
    if ((left || right) && active()) browse((right ? 1 : -1) * (key(VK_SHIFT, live) ? 10 : 1));
    if (pressed('N', live) && active()) d.grid = !d.grid;
}

std::wstring hud() {
    if (g_level != 0 || !d.ready) return {};
    if (!active()) {
        if (!g_help && d.edits.empty()) return {};
        return L"\n\x03" L"M \uc774\ub3d9 \u00b7 C \ubcf5\uc81c \u00b7 V \ubaa9\ub85d \u00b7 B \ubd84\ub9ac \u00b7 Ctrl+Z/Y \u00b7 \ucd08\uc548 " + std::to_wstring(d.edits.size());
    }
    const Edit& e = d.active;
    const Scen& s = entry(e.index);
    const bool detach = e.op == "detach";
    wchar_t line[320];
    swprintf_s(line, L"\n\x01%ls #%d \u00b7 %hs \u00b7 %d\u00B0 \u00b7 %ls",
               detach ? L"\ubd84\ub9ac" : e.op == "copy" ? L"\uc0c8 \ubc30\uce58" : L"\uc774\ub3d9", s.source, s.asset.c_str(),
               (iround(s.yaw) + e.turn + 360) % 360, d.grid ? L"\uaca9\uc790 128" : L"\uc790\uc720");
    if (!s.library_key.empty())
        swprintf_s(line, L"\n\x01[%d/%zu] %hs  %ls  %d\u00b0  %ls", d.palette_pos+1, d.palette.size(),
                   s.group.c_str(), s.label.substr(0, 90).c_str(), e.turn, d.grid ? L"128" : L"");
    std::wstring h = line;
    if (detach) return h + L"\n\x03\ud074\ub9ad\ud558\uba74 \uc120\ud0dd\ud55c \ud48d\uacbd\uc744 \ubcc4\ub3c4 \ubaa9\ub85d\uc5d0 \ubcf4\uad00 \u00b7 Esc \ucde8\uc18c";
    h += L"\n\x02\ud720 \ud68c\uc804 \u00b7 N \uaca9\uc790 \u00b7 , . \ub2e4\ub978 \ubb3c\uccb4 \u00b7 PgUp/Dn \ubd84\ub958 \u00b7 Esc \ucde8\uc18c";
    if (!d.valid) return h + L"\n\x03\ubc30\uce58\ud560 \uc218 \uc788\ub294 \ubc14\ub2e5\uc744 \uac00\ub9ac\ud0a4\uc138\uc694.";
    swprintf_s(line, L"\n\x03\ubc29 %d \u00b7 %d, %d, %d \u00b7 \ud074\ub9ad\uc73c\ub85c \ucd08\uc548 \uc800\uc7a5", e.room, e.x, e.y, e.z);
    return h + line;
}

void draw(std::vector<EdVtx>& hl, std::vector<EdVtx>& tris) {
    if (g_level != 0 || !d.ready || (d.edits.empty() && !active())) return;
    // The original baked geometry is visible until rebuild. Mark replaced sources
    // and the final position for each edit, skipping superseded moves.
    std::vector<bool> done(g_scen.size());
    for (auto it = d.edits.rbegin(); it != d.edits.rend(); ++it) {
        const Edit& e = *it;
        const Scen& s = entry(e.index);
        if (e.op != "copy") {
            if (done[e.index]) continue;
            done[e.index] = true;
            if (std::hypot(s.pos[0] - g_cam.x, s.pos[2] - g_cam.z) < 24576) {
                Pick p;
                p.kind = kScenery; p.index = e.index;
                outline(hl, p, rgba(245, 104, 68, 165));
            }
        }
        if (e.op == "detach" || std::hypot(e.x - g_cam.x, e.z - g_cam.z) > 24576) continue;
        double corners[8][3];
        const double a = e.turn * kEdPi / 180., cs = std::cos(a), sn = std::sin(a);
        for (int i = 0; i < 8; ++i) {
            const double x = s.box[i & 1] - s.pos[0], z = s.box[4 + (i >> 2)] - s.pos[2];
            corners[i][0] = e.x + cs * x + sn * z;
            corners[i][1] = e.y + s.box[2 + ((i >> 1) & 1)] - s.pos[1];
            corners[i][2] = e.z - sn * x + cs * z;
        }
        box_lines(hl, corners, rgba(61, 235, 208, 190));
    }
    if (!active() || !d.valid) return;
    const Edit& e = d.active;
    const double a = e.turn * kEdPi / 180., cs = std::cos(a), sn = std::sin(a);
    const bool detach = e.op == "detach";
    tris.reserve(d.mesh.size());
    for (const Vertex& v : d.mesh) {
        tris.push_back({float(e.x + cs * v.x + sn * v.z), float(e.y + v.y),
                        float(e.z - sn * v.x + cs * v.z), 0});
    }
    for (size_t i = 0; i < tris.size(); i += 3) {
        const auto& p = tris[i]; const auto& q = tris[i + 1]; const auto& r = tris[i + 2];
        const double nx = (q.y-p.y)*(r.z-p.z) - (q.z-p.z)*(r.y-p.y);
        const double ny = (q.z-p.z)*(r.x-p.x) - (q.x-p.x)*(r.z-p.z);
        const double nz = (q.x-p.x)*(r.y-p.y) - (q.y-p.y)*(r.x-p.x);
        const double light = std::fabs(nx*.36 - ny*.8 + nz*.45) / std::sqrt(nx*nx + ny*ny + nz*nz + 1.);
        const uint32_t col = detach ? rgba(255, 74 + iround(80*light), 39, 105)
                                    : rgba(35 + iround(100*light), 155 + iround(96*light), 235, 98);
        tris[i].rgba = tris[i+1].rgba = tris[i+2].rgba = col;
    }
    const uint32_t col = detach ? rgba(255, 110, 45, 230) : rgba(68, 251, 202, 240);
    for (int i = 0; i < 32; ++i)
        for (int j = i; j <= i + 1; ++j) {
            const double angle = j * kEdPi / 16;
            hl.push_back({float(e.x + 192 * std::sin(angle)), float(e.y - 8), float(e.z + 192 * std::cos(angle)), col});
        }
    const double yaw = (entry(e.index).yaw + e.turn) * kEdPi / 180.;
    hl.push_back({float(e.x), float(e.y - 8), float(e.z), col});
    hl.push_back({float(e.x + 350 * std::sin(yaw)), float(e.y - 8), float(e.z + 350 * std::cos(yaw)), col});
}

bool command(const char* line) {
    char op[16] = {};
    int n = 0;
    const int fields = sscanf_s(line, "%15s %d", op, 16u, &n);
    if (fields < 1 || g_level != 0 || !d.ready) return false;
    if (!strcmp(op, "undo") || !strcmp(op, "redo")) return history(op[0] == 'r');
    if (!strcmp(op, "cancel")) { cancel(); return true; }
    if (!strcmp(op, "turn") && fields == 2 && active()) { turn(n); return true; }
    if (!strcmp(op, "grid") && fields == 2) { d.grid = n != 0; return true; }
    if (!strcmp(op, "next")) return browse(1);
    if (!strcmp(op, "group")) return category(n < 0 ? -1 : 1);
    if (!strcmp(op, "pick") && n > 0 && size_t(n) <= d.palette.size()) return browse(n - 1 - d.palette_pos);
    if (!strcmp(op, "status")) {
        log("editor: draft %zu redo %zu active %d valid %d room %d pos %d %d %d turn %d",
            d.edits.size(), d.redo.size(), d.active.index, int(d.valid), d.active.room, d.active.x, d.active.y,
            d.active.z, d.active.turn);
        return true;
    }
    if (strcmp(op, "move") && strcmp(op, "copy") && strcmp(op, "detach")) return false;
    if (fields == 2) {
        const auto it = std::find_if(g_scen.begin(), g_scen.end(), [n](const Scen& s) { return s.source == n; });
        return it != g_scen.end() && begin(op, int(it - g_scen.begin()));
    }
    const Pick p = pick_at(g_px.load(), g_py.load());
    return begin(op, p.kind == kScenery ? p.index : -1);
}
}  // namespace placement

void load_draft() { placement::load(); }
