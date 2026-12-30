// Included by map.cpp: Lara's Home on the screen. The town plan (map_plan.h) under everything, the floors of the houses
// she can walk through on it, the way, the names, what the quests point at. The map's thread paints; pictures of the
// test channel are painted by another, so every painting holds `sheet::gate`.
namespace sheet {
namespace plan = trmap::plan;
using guide::rect;
constexpr double kMetres = 2.359;                       // in a block
constexpr double kCityZ = 486;                          // from here on north the city's own streets are the ground

// Threads stop with the process, not before it: these are never taken apart.
struct Store {
    std::mutex gate;
    std::shared_ptr<const plan::Sheet> file;
    bool asked = false;
    plan::Tiles tiles;
    plan::Names names;
    plan::Net net;
    std::vector<uint8_t> known;                         // by name: she has been at that door
    std::set<std::string> keys;                         // the same as the file has it
};
Store& store() { static Store& s = *new Store; return s; }
int g_light = 0;                                        // 0 by the hour, 1 always the day sheet, 2 always the night one
bool g_guide = true;                                    // [map] route: the way to the objective without being asked
bool g_riding = false;                                  // she moves faster than she runs: the way keeps to where cars go

bool dark() {
    if (g_light) return g_light == 2;
    const int ticks = daylight::clock_ticks().load(std::memory_order_relaxed);
    return daylight::sample(weather::light_ticks(ticks)).night > .5f;
}

// ---- where she has been: the doors of shops and rooms, by their names in the city file. One line each.
void places_path(wchar_t (&out)[MAX_PATH]) { swprintf_s(out, L"%ls\\trr_map\\places.txt", module_dir()); }
void places_read(Store& s) {
    wchar_t path[MAX_PATH];
    places_path(path);
    FILE* f = nullptr;
    if (_wfopen_s(&f, path, L"rb") == 0 && f) {
        char row[64];
        while (fgets(row, sizeof row, f)) {
            row[strcspn(row, "\r\n")] = 0;
            if (*row) s.keys.insert(row);
        }
        fclose(f);
    }
    s.known.assign(s.file->nnames, 0);
    for (size_t i = 0; i < s.file->nnames; ++i) s.known[i] = s.keys.count(s.file->key(s.file->names[i])) != 0;
}
void places_learn(Store& s, int name) {
    s.known[size_t(name)] = 1;
    s.keys.insert(s.file->key(s.file->names[name]));
    wchar_t dir[MAX_PATH], path[MAX_PATH];
    swprintf_s(dir, L"%ls\\trr_map", module_dir());
    CreateDirectoryW(dir, nullptr);
    places_path(path);
    FILE* f = nullptr;
    if (_wfopen_s(&f, path, L"wb") || !f) return;       // known for this evening, then
    for (const auto& k : s.keys) fprintf(f, "%s\n", k.c_str());
    fclose(f);
}

bool ready() {                                          // the gate is held
    Store& s = store();
    if (!s.asked) {
        s.asked = true;
        wchar_t path[MAX_PATH];
        swprintf_s(path, L"%ls\\trr_city\\kingsmere.map", module_dir());
        auto f = std::make_shared<plan::Sheet>();
        std::string why;
        if (f->load(path, why)) {
            s.file = f;
            s.net.open(f);
            places_read(s);
            log("map: the plan of Kingsmere: %d shapes, %d names, %d stretches of street", int(f->nshapes), int(f->nnames), int(f->nedges));
        } else log("map: no plan of Kingsmere (%s): Home is drawn from its floors", why.c_str());
    }
    return s.file != nullptr;
}
// Home with the city: the plan belongs to that level only.
bool here() {
    shortage::Hold look(g_lock, true);
    const bool yes = g_have_level && g_level.number == 0 && g_level.plan.city;
    look.done();
    return yes;
}
bool wanted() { return here() && ready(); }

void shade(Layer& l, int x, int y, int w, int h, uint32_t c, float a) {
    const int x0 = std::max(0, x), x1 = std::min(l.w, x + w), y0 = std::max(0, y), y1 = std::min(l.h, y + h), k = int(a * 256);
    for (int j = y0; j < y1; ++j) for (int i = x0; i < x1; ++i) {
        uint32_t& d = l.pix[size_t(j) * l.w + i];
        const uint32_t rb = ((d & 0xff00ff) * (256 - k) + (c & 0xff00ff) * k) >> 8 & 0xff00ff, g = ((d & 0xff00) * (256 - k) + (c & 0xff00) * k) >> 8 & 0xff00;
        d = 0xff000000u | rb | g;
    }
}
int wide(Layer& l, const std::wstring& s, HFONT f) {
    SelectObject(l.tdc, f);
    SIZE z{};
    GetTextExtentPoint32W(l.tdc, s.c_str(), int(s.size()), &z);
    return z.cx;
}
std::wstring far_away(double blocks) {
    wchar_t s[32];
    const double m = blocks * kMetres;
    if (m < 995) swprintf_s(s, L"%d m", int(m / 10 + .5) * 10);
    else swprintf_s(s, L"%.1f km", m / 1000);
    return s;
}

// ---- the way: over the level's floors, along the streets, or one after the other
struct Way {
    trmap::Navigation floors;
    plan::Net net;
    std::vector<plan::Step> steps;
    double left = -1;                                   // blocks to go, -1: there is no way
    double tx = 0, tz = 0;                              // blocks
    int ty = 0;
    bool set = false, own = false;                      // own: she put the mark herself
    // What the steps were worked out for.
    LONG session = -1, geometry = -1;
    double px = 1e9, pz = 1e9, gx = 1e9, gz = 1e9;      // her; the floors' goal
    int piece = -1;                                     // the floor she was on when the goal was set
    bool built = false;

    void clear() { set = own = false; steps.clear(); left = -1; floors.clear(); gx = 1e9; }
    void aim(double x, double z, int y, bool mine) {
        if (set && own == mine && std::hypot(x - tx, z - tz) < .5) return;
        tx = x; tz = z; ty = y; own = mine; set = true;
        px = 1e9;
        gx = 1e9;
        if (net.ready()) net.target(x, z);
    }
    void ground() {                                     // the floors as they are now
        if (session != g_session) { session = g_session; geometry = -1; }
        if (built && geometry == g_geometry) return;
        trmap::Level now;
        shortage::Hold look(g_lock, true);
        geometry = g_geometry;
        now.number = g_level.number;
        now.rooms = g_level.rooms;
        now.plan = g_level.plan;
        look.done();
        floors.build(now);
        built = true;
        gx = 1e9;
    }
    // Her way over the floors to a point; out: the points, smoothed where she is on a road.
    bool walk(const Pose& p, double x, double z, int y, std::vector<plan::Step>& out) {
        ground();
        const int on = floors.from(p.x, p.y, p.z);
        if (std::hypot(x - gx, z - gz) > .5 || (on >= 0 && on != piece)) {
            piece = on;
            floors.set({int(x * 1024), int(z * 1024)}, y, on);
            gx = x;
            gz = z;
        }
        if (!floors.active()) return false;
        floors.track(p.x, p.y, p.z);
        std::vector<trmap::Navigation::Pace> all;
        floors.trace(all);
        out.clear();
        for (const auto& q : all) out.push_back({q.x, q.z, !q.road});
        return out.size() > 1;
    }
    static double length(const std::vector<plan::Step>& s) {
        double d = 0;
        for (size_t i = 1; i < s.size(); ++i) d += std::hypot(s[i].x - s[i - 1].x, s[i].z - s[i - 1].z);
        return d;
    }
    void update(const Pose& p, bool driving) {
        if (!set) return;
        const double x = p.x / 1024., z = p.z / 1024.;
        if (std::hypot(x - px, z - pz) < .3 && (!built || geometry == g_geometry)) return;
        px = x;
        pz = z;
        steps.clear();
        left = -1;
        if (std::hypot(x - tx, z - tz) < 2.2 && std::abs(p.y - ty) < 2600) { if (own) clear(); return; }
        const bool here = z >= kCityZ, there = tz >= kCityZ;
        std::vector<plan::Step> part;
        if (!here && !there) {
            if (walk(p, tx, tz, ty, steps)) left = length(steps);
            return;
        }
        if (!net.active()) return;
        // On the net already, or first over the floors to its nearest road.
        const auto on = net.nearest(x, z, here ? 60 : 160);
        if (here || (on.edge >= 0 && on.off < 6)) {
            if (there) { left = net.way(x, z, driving, steps); return; }
            // Out of the city: by road as near as a road goes, then over the country.
            const double d = net.way(x, z, driving, steps);
            if (d >= 0) left = d;
            return;
        }
        if (on.edge < 0) return;
        if (!walk(p, on.x, on.z, 2560, part)) part.clear();
        const double d = net.way(on.x, on.z, driving, steps);
        if (d < 0) { steps.clear(); return; }
        if (!part.empty()) { steps.erase(steps.begin()); steps.insert(steps.begin(), part.begin(), part.end()); }
        left = d + (part.empty() ? on.off : length(part));
    }
    // at: from blocks to the picture.
    template <class At> void draw(uint32_t* pix, int w, int h, double thick, At at) const {
        if (!set) return;
        const double t = thick;
        for (int pass = 0; pass < 2; ++pass)
            for (size_t i = 1; i < steps.size(); ++i) {
                double x0, y0, x1, y1;
                at(steps[i - 1].x, steps[i - 1].z, x0, y0);
                at(steps[i].x, steps[i].z, x1, y1);
                if (std::max(x0, x1) < -20 || std::max(y0, y1) < -20 || std::min(x0, x1) > w + 20 || std::min(y0, y1) > h + 20) continue;
                if (!steps[i].foot) {
                    plan::line(pix, w, h, x0, y0, x1, y1, pass ? t : t + std::max(2., t * .55), pass ? 0x9d4dff : 0x35136b);
                    continue;
                }
                const double len = std::hypot(x1 - x0, y1 - y0);        // on foot: dots
                for (double s = run_; s < len; s += t * 2.1)
                    plan::disc(pix, w, h, x0 + (x1 - x0) * s / len, y0 + (y1 - y0) * s / len, pass ? t * .55 : t * .55 + std::max(1.2, t * .22), pass ? 0x9d4dff : 0x35136b);
            }
        double x, y;
        at(tx, tz, x, y);
        if (own && x > -30 && y > -30 && x < w + 30 && y < h + 30) {
            plan::disc(pix, w, h, x, y, t * 2.1 + 2, 0xfbf6ff);
            plan::disc(pix, w, h, x, y, t * 2.1, 0x8f3ff2);
            plan::disc(pix, w, h, x, y, t * .85, 0xfbf6ff);
        }
    }
private:
    static constexpr double run_ = 0;
};
struct Guide {                                          // the live one and the test channel's
    Way way;
    int x = -1, y = -1, request = 0;
    bool cursor = false, hushed = false;                // hushed: she wiped the objective's way off
    int hush_goal = -1;
};
Guide live, test;

// The way to what the story asks for, while she has set no mark of her own.
void follow(Guide& g, const objectives::Page& page, const Pose& p) {
    if (!g.way.net.ready()) g.way.net.open(store().file);
    if (g.way.set && g.way.own) return;
    const objectives::Pin* want = nullptr;
    double best = 1e18;
    if (g_guide) for (int i = 0; i < page.count; ++i) {
        const auto& pin = page.pins[i];
        const double d = std::hypot(double(pin.x) - p.x, double(pin.z) - p.z);
        if (guide::focus == i && g_open) { want = &pin; break; }
        if (!side(pin.goal) && d < best) { best = d; want = &pin; }
    }
    // Near enough to see it, and inside the house: she looks for herself.
    if (!want || std::hypot(double(want->x) - p.x, double(want->z) - p.z) < 26 * 1024.) { g.way.clear(); return; }
    if (g.hushed && g.hush_goal == int(want->goal)) { g.way.clear(); return; }
    g.hushed = false;
    g.way.aim(want->x / 1024., want->z / 1024., want->y + 770, false);
}

bool in_house(const Pose& p) { return p.x < 71 * 1024 && p.x > 26 * 1024 && p.z > 22 * 1024 && p.z < 68 * 1024; }

// The words for a car of hers, a workshop, the next flag of a race. A car in its bay has no sign of its own: the coach house has one, and
// says so when it is the Eldermere that stands there, the only car with a name.
void cars(std::vector<plan::Extra>& out, bool ko) {
    if (!veh_rt::active_in_level()) return;
    const auto pins = veh_rt::snapshot_map_pins();
    const auto the_six = [](const veh_rt::VehicleMapPin& p) { return p.kind == veh_rt::MapPinKind::OwnedCar && !std::strcmp(p.label, "km_tourer"); };
    const auto at_home = [&](const veh_rt::VehicleMapPin& p) {       // in one of the bays: a row along x, with the garage's pin in its middle
        if (p.kind != veh_rt::MapPinKind::OwnedCar || p.wrecked) return false;
        for (int i = 0; i < pins.count; ++i)
            if (pins.pins[i].kind == veh_rt::MapPinKind::ManorGarage && std::abs(p.x_blk - pins.pins[i].x_blk) < 4.5 && std::abs(p.z_blk - pins.pins[i].z_blk) < 1) return true;
        return false;
    };
    bool there = false;
    for (int i = 0; i < pins.count; ++i) there = there || (the_six(pins.pins[i]) && at_home(pins.pins[i]));
    for (int i = 0; i < pins.count; ++i) {
        const auto& p = pins.pins[i];
        if (at_home(p)) continue;
        plan::Extra e{p.x_blk, p.z_blk, L"", plan::Car, 46, 0, 0};
        switch (p.kind) {
            case veh_rt::MapPinKind::ManorGarage: e.text = there ? (ko ? L"\ucc28\uace0 \u00b7 \uc5d8\ub354\ubbf8\uc5b4" : L"Garage \u00b7 the Eldermere") : ko ? L"\ucc28\uace0" : L"Garage"; e.sign = plan::Garage; e.colour = 0x7a5a20; break;
            case veh_rt::MapPinKind::Coachworks: e.text = ko ? L"\uc815\ube44\uc18c" : L"Coachworks"; e.sign = plan::Garage; e.colour = 0x7a5a20; break;
            case veh_rt::MapPinKind::TrialCheckpoint: e.text = ko ? L"\ub2e4\uc74c \uae43\ubc1c" : L"Next flag"; e.sign = plan::NoSign; e.rank = 6; e.colour = 0xb02c1c; break;
            default:
                if (the_six(p)) e.text = p.wrecked ? (ko ? L"\ubd80\uc11c\uc9c4 \uc5d8\ub354\ubbf8\uc5b4" : L"The Eldermere, wrecked") : ko ? L"\uc5d8\ub354\ubbf8\uc5b4" : L"The Eldermere";
                else e.text = p.wrecked ? (ko ? L"\ubd80\uc11c\uc9c4 \ub0b4 \ucc28" : L"My car, wrecked") : ko ? L"\ub0b4 \ucc28" : L"My car";
                e.colour = 0x28405c;
        }
        out.push_back(e);
    }
}

// ---- the big map
struct Frame { int left = 0, w = 0, h = 0, bar = 0; double cx = 0, cz = 0, scale = 1; };       // blocks, pixels a block
double ui_of(int h) { return h / 1080.; }
void limit(double& cx, double& cz, double scale, int h) {
    const double tall = h / scale * .5;                 // blocks above and below the middle
    cx = std::max(-240., std::min(400., cx));
    cz = std::max(std::max(-60., -320 + tall), std::min(std::min(1040., 1296 - tall), cz));
}

// The whole sheet, small, with a frame for what one sees of it.
struct Inset { std::vector<uint32_t> pix; int w = 0, h = 0, ui = 0; bool night = false; };
Inset g_inset;
constexpr double kInset[4] = {-214, 350, -34, 1016};    // west, east, south, north
struct Rect { int x, y, w, h; };
Rect inset_box(const Layer& l, const Frame& f) {
    const int h = l.h * 24 / 100, w = int(h * (kInset[1] - kInset[0]) / (kInset[3] - kInset[2])), m = std::max(8, l.h / 60);
    if (f.h / f.scale > (kInset[3] - kInset[2]) * .42 || f.w < w * 4) return {0, 0, 0, 0};
    return {l.w - w - m, m + l.h / 18, w, h};
}
void inset(Layer& l, const Frame& f, const Pose& p, bool night) {
    const double x0 = kInset[0], x1 = kInset[1], z0 = kInset[2], z1 = kInset[3];
    const auto [X, Y, w, h] = inset_box(l, f);
    if (!w) return;
    if (g_inset.w != w || g_inset.h != h || g_inset.night != night) {
        const double s = plan::level_scale(0, ui_of(l.h));
        const int W = int((x1 - x0) * s), H = int((z1 - z0) * s);
        std::vector<uint32_t> big(size_t(W) * H);
        store().tiles.compose(big.data(), W, W, H, (x0 + x1) * .5, (z0 + z1) * .5, s, true);
        g_inset = {std::vector<uint32_t>(size_t(w) * h), w, h, 0, night};
        for (int y = 0; y < h; ++y) for (int x = 0; x < w; ++x) {
            const int xa = x * W / w, xb = std::max(xa + 1, (x + 1) * W / w), ya = y * H / h, yb = std::max(ya + 1, (y + 1) * H / h);
            unsigned c[3] = {}, n = 0;
            for (int j = ya; j < yb; ++j) for (int i = xa; i < xb; ++i, ++n) for (int q = 0; q < 3; ++q) c[q] += big[size_t(j) * W + i] >> 8 * q & 255;
            g_inset.pix[size_t(y) * w + x] = 0xff000000u | c[2] / n << 16 | c[1] / n << 8 | c[0] / n;
        }
    }
    const int t = std::max(1, l.h / 900);
    rect(l, X - t, Y - t, w + 2 * t, h + 2 * t, 0xff2a3944);
    for (int y = 0; y < h; ++y) memcpy(l.pix + size_t(Y + y) * l.w + X, g_inset.pix.data() + size_t(y) * w, size_t(w) * 4);
    const double k = w / (x1 - x0);
    const int a = std::max(0, int((f.cx - f.w * .5 / f.scale - x0) * k)), b = std::min(w - 1, int((f.cx + f.w * .5 / f.scale - x0) * k)),
              c = std::max(0, int((z1 - f.cz - f.h * .5 / f.scale) * k)), d = std::min(h - 1, int((z1 - f.cz + f.h * .5 / f.scale) * k));
    const uint32_t line = night ? 0xfff0e8d0u : 0xff8a2a1cu;
    if (a < b && c < d) {
        rect(l, X + a, Y + c, b - a + 1, t + 1, line);
        rect(l, X + a, Y + d, b - a + 1, t + 1, line);
        rect(l, X + a, Y + c, t + 1, d - c + 1, line);
        rect(l, X + b, Y + c, t + 1, d - c + 1, line);
    }
    if (p.ok) {
        const double x = X + (p.x / 1024. - x0) * k, y = Y + (z1 - p.z / 1024.) * k;
        plan::disc(l.pix, l.w, l.h, x, y, std::max(3., l.h / 300.) + 1.5, 0xffffff);
        plan::disc(l.pix, l.w, l.h, x, y, std::max(3., l.h / 300.), 0x0a6fae);
    }
}

// The column's title: the town, the manor with its grounds as far as the gate on the road, the country between.
const wchar_t* region(double x, double z, bool ko) {
    if (z >= kCityZ) return ko ? L"\ud0b9\uc2a4\ubbf8\uc5b4" : L"Kingsmere";
    if (x > -4 && x < 106 && z > 10 && z < 78) return ko ? L"\ud06c\ub85c\ud504\ud2b8 \uc800\ud0dd" : L"Croft Manor";
    return ko ? L"\uc2dc\uace8" : L"The countryside";
}
// Where that is, in words: the street and the quarter.
std::wstring where(const Store& s, double x, double z, bool ko, double yaw = 1e9) {
    std::wstring out;
    const int place = s.file->area_at(x, z, 1), quarter = s.file->area_at(x, z, 2);
    const auto at = s.net.nearest(x, z, 9, yaw);
    if (place >= 0) out = s.file->word(s.file->names[place], ko);
    else if (at.edge >= 0 && s.net.edge(at.edge).name >= 0) out = s.file->word(s.file->names[s.net.edge(at.edge).name], ko);
    if (quarter >= 0) {
        if (!out.empty()) out += L" \u00b7 ";
        out += s.file->word(s.file->names[quarter], ko);
    }
    return out;
}

void paint(Layer& L, const Pose& pose, double cx, double cz, double scale, const objectives::Page& page, int focus, Guide& g, bool wait, float words) {
    Store& s = store();
    const double ui = ui_of(L.h);
    const bool night = dark(), ko = page.ko || quest_in_korean();
    Frame f;
    f.left = page.count ? guide::width(L.w, L.h) : 0;
    f.bar = std::max(24, L.h / 20);
    f.w = L.w - f.left;
    f.h = L.h - f.bar;
    f.cx = cx / 1024;
    f.cz = cz / 1024;
    f.scale = scale;
    s.tiles.open(s.file, ui, night);
    s.names.open(s.file, ui, ko, night);
    s.tiles.compose(L.pix + f.left, L.w, f.w, f.h, f.cx, f.cz, f.scale, wait);
    trmap::View v;
    v.ppu = f.scale / 1024;
    v.cx = cx - f.left * .5 / v.ppu;
    v.cz = cz - f.bar * .5 / v.ppu;
    v.w = L.w;
    v.h = L.h;
    v.lara = pose.ok;
    v.lara_x = pose.x;
    v.lara_y = in_house(pose) ? pose.y : 2560;
    v.lara_z = pose.z;
    v.lara_yaw = pose.yaw;
    v.marker = false;
    v.sheet = night ? 2 : 1;
    v.left = f.left;
    v.now_ms = uint32_t(GetTickCount64());
    std::vector<trmap::Mark> marks;
    const double z1080 = f.scale / ui;
    shortage::Hold look(g_lock, true);
    if (z1080 > 9 || (in_house(pose) && z1080 > 5)) {
        v.marks = g_marks_on;
        trmap::paint(g_level, v, L.pix);
    }
    if (g_marks_on) marks = g_level.marks;
    look.done();
    const auto X = [&](double x) { return f.left + f.w * .5 + (x - f.cx) * f.scale; };
    const auto Y = [&](double z) { return f.h * .5 + (f.cz - z) * f.scale; };

    // A mark set or wiped, then the way.
    if (!g.way.net.ready()) g.way.net.open(s.file);
    const int action = g.request;
    g.request = 0;
    if (action == 3) {
        if (g.way.own) g.way.clear();
        else if (g.way.set) {
            g.hushed = true;
            for (int i = 0; i < page.count; ++i) if (!side(page.pins[i].goal)) { g.hush_goal = int(page.pins[i].goal); break; }
        }
    } else if (action) {
        double x = f.cx, z = f.cz;
        if (action == 1) {
            x = f.cx + (g.x - f.left - f.w * .5) / f.scale;
            z = f.cz + (f.h * .5 - g.y) / f.scale;
            const int sign = s.names.at(g.x - f.left, g.y);             // a click on a sign means the place itself
            if (sign >= 0) { x = s.file->x(s.file->names[sign].at[0]); z = s.file->z(s.file->names[sign].at[1]); }
        }
        if ((action == 2 || (g.x >= f.left && g.y < f.h))) g.way.aim(x, z, 2560, true);
    }
    follow(g, page, pose);
    g.way.update(pose, g_riding);
    // Drawn into the map's own part only: what sticks out is covered by the column and the bar.
    g.way.draw(L.pix, L.w, L.h, std::max(3.5, 6.5 * ui), [&](double x, double z, double& u, double& w) { u = X(x); w = Y(z); });

    std::vector<plan::Blot> blots;
    std::vector<plan::Extra> extras;
    if (pose.ok) blots.push_back({pose.x / 1024., pose.z / 1024., 24 * ui});
    const double badge = std::max(9, L.h / 68);
    const int level = plan::level_near(f.scale, ui);
    const double at_level = plan::level_scale(level, ui);
    const auto marks_at = guide::settle(page, v.lara_x, v.lara_z, at_level / 1024, L.h);
    for (int i = 0; i < page.count; ++i) {              // where the mark is drawn, which near her is not the place itself
        const auto& pin = page.pins[i];
        const double x = pin.x / 1024. + marks_at[i].x / at_level, z = pin.z / 1024. - marks_at[i].y / at_level;
        blots.push_back({x, z, badge * 1.25});
        if (marks_at[i].side) blots.push_back({x + marks_at[i].side * badge * 1.9 / at_level, z, badge * .7});      // its letter
        const bool lettered = page.count > 1 && i < 2 && marks_at[0].side * marks_at[1].side < 0;       // side by side: A and B say it, the column has the names
        if (pin.name[0] && !lettered) extras.push_back({x, z, pin.name, plan::NoSign, uint8_t(side(pin.goal) ? 47 : 5), side(pin.goal) ? 0x0c6a58u : 0x8a5a00u, float(badge * 1.25)});
    }
    if (g.way.own) blots.push_back({g.way.tx, g.way.tz, 14 * ui});
    cars(extras, ko);
    if (words > 0) s.names.around(std::move(blots), std::move(extras), s.known);
    const int m = std::max(8, L.h / 60), line = std::max(20, L.h / 28);
    struct Label { int x, w; std::wstring t; COLORREF c; };
    std::vector<Label> labels;
    int tx = f.left + m;
    const auto label = [&](const std::wstring& t, COLORREF c) {
        labels.push_back({tx, wide(L, t, L.f_small) + m * 3 / 2, t, c});
        tx += labels.back().w + m / 2;
    };
    const std::wstring here = in_house(pose) ? (ko ? L"\ud06c\ub85c\ud504\ud2b8 \uc800\ud0dd" : L"Croft Manor") : where(s, pose.x / 1024., pose.z / 1024., ko);
    label((ko ? L"\ub0b4 \uc704\uce58   " : L"You are here   ") + (here.empty() ? std::wstring(ko ? L"\uc57c\uc678" : L"in the open") : here), RGB(150, 226, 255));
    wchar_t balance[32];account::format(balance,account::money()); // JOY account
    label(balance,RGB(242,210,145));
    if (g.way.set)
        label(g.way.left < 0 ? (ko ? L"\uc774\uc5b4\uc9c0\ub294 \uae38 \uc5c6\uc74c" : L"No way there") : (g.way.own ? (ko ? L"\ubaa9\uc801\uc9c0   " : L"Your mark   ") : ko ? L"\ubaa9\ud45c   " : L"Objective   ") + far_away(g.way.left),
              RGB(222, 184, 255));
    std::vector<plan::Names::Hole> holes;
    for (const auto& q : labels) holes.push_back({q.x - f.left, m, q.x + q.w - f.left, m + line});
    holes.push_back({f.w - m - line * 2, m, f.w - m, m + line});
    const auto box = inset_box(L, f);
    if (box.w) holes.push_back({box.x - f.left, box.y, box.x + box.w - f.left, box.y + box.h});
    double blocks = 100 * std::pow(10, std::floor(std::log10(L.h * .16 / f.scale * kMetres / 100))) / kMetres;       // metres in ones, twos and fives
    for (double k : {5., 2.}) if (blocks * k * f.scale < L.h * .2) { blocks *= k; break; }
    const int long_ = int(blocks * f.scale), sx = L.w - m - long_ - m, sy = f.h - m - line;
    const bool ruler = f.w > long_ * 3;
    if (ruler) holes.push_back({sx - m - f.left, sy, sx + long_ + m - f.left, sy + line});
    guide::Boxes keep = holes;
    for (auto& q : keep) { q.x0 += f.left; q.x1 += f.left; }
    for (const auto& q : guide::rim(page, focus, v, L.w, L.h, f.left, f.bar, keep)) {  // marks at the edge
        const int r = int(badge * 1.6);
        holes.push_back({q.first - r - f.left, q.second - r, q.first + r - f.left, q.second + r});
    }
    if (words > 0) s.names.draw(L.pix + f.left, L.w, f.w, f.h, f.cx, f.cz, level, words, holes);

    if (page.count) guide::pins(L, page, focus, v, f.left, f.bar, keep);
    const double lx = X(pose.x / 1024.), ly = Y(pose.z / 1024.);
    if (pose.ok && lx >= f.left && lx < L.w && ly >= 0 && ly < f.h) player(L, lx, ly, pose.yaw * (6.283185307179586 / 65536.), std::max(15., L.h * .027));

    // What the sheet says about itself: where she is, how far it is, north, a scale.
    for (const auto& q : labels) {
        shade(L, q.x, m, q.w, line, 0x0b121a, .84f);
        text(L, q.t.c_str(), L.f_small, q.x + q.w / 2, m + line / 2, 1, q.c);
    }
    shade(L, L.w - m - line * 2, m, line * 2, line, 0x0b121a, .84f);
    text(L, L"N", L.f_small, L.w - m - line * 3 / 2, m + line / 2, 1, guide::paper);
    trmap::arrow(L.pix, L.w, L.h, L.w - m - line * .55, m + line * .47, 0., line * .56, .96f, .91f, .8f);
    inset(L, f, pose, night);
    if (ruler) {
        wchar_t t[24];
        const double metres = blocks * kMetres;
        if (metres < 1000) swprintf_s(t, L"%d m", int(metres + .5));
        else swprintf_s(t, L"%d km", int(metres / 1000 + .5));
        shade(L, sx - m, sy, long_ + 2 * m, line, 0x0b121a, .84f);
        const int b = std::max(2, L.h / 540);
        rect(L, sx, sy + line - 3 * b, long_, b, 0xfff5f0e0);
        rect(L, sx, sy + line - 5 * b, b, 3 * b, 0xfff5f0e0);
        rect(L, sx + long_ - b, sy + line - 5 * b, b, 3 * b, 0xfff5f0e0);
        text(L, t, L.f_small, sx + long_ / 2, sy + line * 2 / 5, 1, guide::paper);
    }
    // The bar with the keys.
    rect(L, f.left, f.h, f.w, f.bar, guide::ink);
    wchar_t shut[200];
    std::vector<std::wstring> bits;
    using keys::name;
    const bool pad = keys::device() != keys::Keyboard;
    if (ko) bits = {name(L"\ud074\ub9ad", keys::PadA) + L"  \ubaa9\uc801\uc9c0", name(L"Del", keys::PadX) + L"  \ud574\uc81c",
                    (pad ? name(L"", keys::PadLT) + L" " + name(L"", keys::PadRT) : L"\ud720") + L"  \ud655\ub300\u00b7\ucd95\uc18c",
                    name(L"Space", keys::PadY) + L"  \ub0b4 \uc704\uce58", name(L"N", keys::PadL3) + L"  \ub0ae\u00b7\ubc24"};
    else bits = {name(L"Click", keys::PadA) + L"  Set a mark", name(L"Del", keys::PadX) + L"  Clear",
                 (pad ? name(L"", keys::PadLT) + L" " + name(L"", keys::PadRT) : L"Wheel") + L"  Zoom",
                 name(L"Space", keys::PadY) + L"  Back to Lara", name(L"N", keys::PadL3) + L"  Day / night"};
    swprintf_s(shut, ko ? L"%ls  \ub2eb\uae30" : L"%ls  Close", name(g_key_name, keys::PadB).c_str());
    bits.push_back(shut);
    std::wstring row;
    for (size_t n = bits.size(); n > 1; --n) {          // as many as there is room for; how to close it stays
        row.clear();
        for (size_t i = 0; i + 1 < n; ++i) row += bits[i] + L"      ";
        row += bits.back();
        if (wide(L, row, L.f_small) < f.w - 2 * m) break;
    }
    text(L, row.c_str(), L.f_small, f.left + f.w / 2, f.h + f.bar / 2, 1, guide::muted);
    if (g.cursor && g.x >= f.left && g.y < f.h) {
        const int r = std::max(6, L.h / 70), gap = std::max(2, r / 3), t = std::max(1, r / 9);
        for (int a : {-1, 1}) for (int j = 1; j >= 0; --j) {
            const uint32_t c = j ? 0xff170f2cu : 0xffffffffu;
            const int o = a > 0 ? gap : -r;
            rect(L, g.x + o - j, g.y - t - j, r - gap + 2 * j, 2 * t + 2 * j, c);
            rect(L, g.x - t - j, g.y + o - j, 2 * t + 2 * j, r - gap + 2 * j, c);
        }
    }
    if (f.left) {
        guide::panel(L, page, focus, f.left, region(pose.x / 1024., pose.z / 1024., ko));
        paint_key(L, marks, std::max(3, L.h / 72), L.h - std::max(14, L.h * 49 / 1000) * 5);
    }
}

// ---- the minimap
struct Near {                                           // what it remembers from one picture to the next
    double x = 1e9, z = 1e9, speed = 0, blocks = 30, yaw = 1e9;
    ULONGLONG when = 0, asked = 0, since = 0, changed = 0;
    std::wstring name, under, next, next_under;
    double forced = -1;                                 // the test's speed
    float caption = 0;

    void move(const Pose& p, ULONGLONG now) {
        const double u = p.x / 1024., v = p.z / 1024., dt = when ? std::min(.5, double(now - when) / 1000.) : 0;
        if (dt > 0) {
            const double d = std::hypot(u - x, v - z), raw = d / dt;
            if (raw < 60) speed += (raw - speed) * std::min(1., dt * 2.2);          // not when she is put somewhere else
            if (d > .02) yaw = std::atan2(u - x, v - z);
        }
        if (forced >= 0) speed = forced;
        x = u;
        z = v;
        when = now;
        g_riding = speed > 2.4;
        const double want = in_house(p) ? g_mm_blocks : g_mm_blocks * 2.1 + std::min(60., 4.6 * std::max(0., speed - .6));
        blocks = forced >= 0 || blocks > 200 ? want : blocks + (want - blocks) * std::min(1., dt * 1.6);
    }
    // The name of the street or place she has come into: when it has been the same for a moment.
    void read(Store& s, const Pose& p, bool ko, ULONGLONG now) {
        if (now - asked >= 160 || forced >= 0) {
            asked = now;
            const double u = p.x / 1024., v = p.z / 1024.;
            std::wstring a, b;
            if (!in_house(p)) {
                const int place = speed < 3 ? s.file->area_at(u, v, 1) : -1, quarter = s.file->area_at(u, v, 2);
                const auto at = s.net.nearest(u, v, 7.5, speed > 1.2 ? yaw : 1e9);
                for (size_t i = 0; i < s.file->nnames; ++i) {
                    const auto& n = s.file->names[i];
                    const bool door = (n.flags & plan::Unseen) != 0;
                    if (!door && n.what != plan::Country) continue;
                    if (std::hypot(s.file->x(n.at[0]) - u, s.file->z(n.at[1]) - v) > (door ? 4.5 : 11.)) continue;
                    if (door && !s.known[i] && speed < 6) places_learn(s, int(i));
                    if (speed < 2.5) a = s.file->word(n, ko);
                }
                if (a.empty()) {
                    if (place >= 0) a = s.file->word(s.file->names[place], ko);
                    else if (at.edge >= 0 && s.net.edge(at.edge).name >= 0) a = s.file->word(s.file->names[s.net.edge(at.edge).name], ko);
                }
                if (quarter >= 0) b = s.file->word(s.file->names[quarter], ko);
                if (a.empty()) std::swap(a, b);
            }
            if (a != next) { next = a; next_under = b; since = now; }
            else next_under = b;
        }
        if (next != name && (now - since > (next.empty() ? 1500u : 600u) || forced >= 0)) { name = next; changed = now; }
        if (next == name && under != next_under) under = next_under;
        const double t = double(now - changed) / 1000;
        const bool held = speed > 3.4;                  // at the wheel it stays: a glance must do
        caption = name.empty() ? 0.f : forced >= 0 ? 1.f : float(std::min(1., t / .25) * (held ? 1. : std::max(0., std::min(1., (6 - t) / .8))));
    }
};
Near near_live, near_test;

int caption_room(int size) { return size * 27 / 100; }

void paint_mini(Layer& L, const Pose& pose, const objectives::Page& page, double rot, ULONGLONG now, std::vector<uint32_t>& scratch, Guide& g, Near& near_, bool wait) {
    Store& s = store();
    const int size = L.w, cap = L.h - size, oy = g_mm_corner & 2 ? cap : 0;         // the words stand towards the middle of the screen
    const double ui = size / 237.6;                     // what it is at 1080 lines
    const bool night = dark(), ko = page.ko || quest_in_korean();
    near_.move(pose, now);
    near_.read(s, pose, ko, now);
    g.way.update(pose, near_.speed > 2.4);
    const double scale = size / near_.blocks, ahead = size * .2 * std::min(1., std::max(0., near_.speed - 1.5) / 5);
    const double big = sheet_ui;
    s.tiles.open(s.file, sheet_ui, night);
    const int level = plan::level_over(scale, sheet_ui);
    const double ls = plan::level_scale(level, sheet_ui), k = ls / scale, c = size * .5, my = c + ahead;
    const int d = int(2 * (c + ahead) * k) + 6;
    scratch.resize(size_t(d) * d);
    const double u = pose.x / 1024., v = pose.z / 1024.;
    s.tiles.compose(scratch.data(), d, d, d, u, v, ls, wait);
    if (in_house(pose) || scale > 9 * big) {
        trmap::View w;
        w.cx = pose.x;
        w.cz = pose.z;
        w.ppu = ls / 1024;
        w.w = w.h = d;
        w.lara = true;
        w.marker = false;
        w.lara_x = pose.x;
        w.lara_y = in_house(pose) ? pose.y : 2560;
        w.lara_z = pose.z;
        w.sheet = night ? 2 : 1;
        shortage::Hold look(g_lock, true);
        trmap::paint(g_level, w, scratch.data());
        look.done();
    }
    std::fill_n(L.pix, size_t(L.w) * L.h, 0u);
    uint32_t* out = L.pix + size_t(oy) * size;
    const double cs = std::cos(rot), sn = std::sin(rot);
    // The sheet lies on whole pixels: her own place on it is a little beside the middle.
    const double fx = (u - s.file->west) * ls - std::round((u - s.file->west) * ls - d * .5),
                 fy = (s.file->south + s.file->span - v) * ls - std::round((s.file->south + s.file->span - v) * ls - d * .5);
    const int far_x = int(std::lround(k * cs * 65536)), far_y = int(std::lround(k * sn * 65536));       // a pixel to the right, on the sheet
    for (int y = 0; y < size; ++y) {
        const double dy = y + .5 - c, half = std::sqrt(std::max(0., c * c - dy * dy)), ey = (y + .5 - my) * k;
        const int xa = std::max(0, int(c - half)), xb = std::min(size, int(c + half) + 1);
        const double ex = (xa + .5 - c) * k;
        int u16 = int(std::lround((fx + ex * cs - ey * sn - .5) * 65536)), v16 = int(std::lround((fy + ey * cs + ex * sn - .5) * 65536));
        for (int x = xa; x < xb; ++x, u16 += far_x, v16 += far_y) {
        const int i = std::max(0, std::min(d - 2, u16 >> 16)), j = std::max(0, std::min(d - 2, v16 >> 16));
        const uint32_t p = uint32_t(u16 >> 8 & 255), q = uint32_t(v16 >> 8 & 255);
        const uint32_t* a = scratch.data() + size_t(j) * d + i;
        const uint32_t* b = a + d;
        const uint32_t rb0 = ((a[0] & 0xff00ff) * (256 - p) + (a[1] & 0xff00ff) * p) >> 8 & 0xff00ff, g0 = ((a[0] & 0xff00) * (256 - p) + (a[1] & 0xff00) * p) >> 8 & 0xff00,
                       rb1 = ((b[0] & 0xff00ff) * (256 - p) + (b[1] & 0xff00ff) * p) >> 8 & 0xff00ff, g1 = ((b[0] & 0xff00) * (256 - p) + (b[1] & 0xff00) * p) >> 8 & 0xff00;
        const uint32_t rb = (rb0 * (256 - q) + rb1 * q) >> 8 & 0xff00ff, gg = (g0 * (256 - q) + g1 * q) >> 8 & 0xff00;
        out[size_t(y) * size + x] = 0xff000000u | rb | gg;
        }
    }
    const auto at = [&](double x, double z, double& px, double& py) {
        const double a = (x - u) * scale, b = (v - z) * scale;
        px = c + a * cs + b * sn;
        py = my + b * cs - a * sn;
    };
    g.way.draw(out, size, size, std::max(3.5, 6. * ui), at);
    // The signs of what one can enter, upright whichever way the plan is turned.
    const double r = std::max(5.5, 7.6 * ui);
    std::vector<std::pair<double, double>> put;
    const auto sign = [&](double x, double z, uint8_t what, uint32_t colour) {
        double px, py;
        at(x, z, px, py);
        if (std::hypot(px - c, py - c) > c - r - 4 * ui || std::hypot(px - c, py - my) < r * 2) return;
        for (const auto& o : put) if (std::hypot(o.first - px, o.second - py) < r * 2.1) return;
        put.push_back({px, py});
        plan::sign_icon(out, size, size, px, py, r, what, colour);
    };
    if (scale > 3.2 * big) for (size_t i = 0; i < s.file->nnames; ++i) {
        const auto& n = s.file->names[i];
        if (n.sign && n.what != plan::Mansion)
            sign(s.file->x(n.at[0]), s.file->z(n.at[1]), n.sign, n.what == plan::Shop ? 0xac3026 : n.what == plan::Station ? 0x34343c : n.what == plan::Landmark ? 0x762e24 : 0x5c4a2a);
    }
    std::vector<plan::Extra> own;
    cars(own, ko);
    for (const auto& e : own) if (e.sign) sign(e.x, e.z, e.sign, e.colour);
    const double R = c - 1.5 * ui, rim = 2.4 * ui, nr = R - rim - 9 * ui, nx = c - std::sin(rot) * nr, ny = c - std::cos(rot) * nr;
    plan::disc(L.pix, L.w, L.h, nx, ny + oy, 8.5 * ui, 0x0b121a, .85f);
    text(L, L"N", L.f_small, int(nx), int(ny) + oy, 1, RGB(240, 228, 200));
    // What the quests point at: in its place, or on the rim in its direction.
    const double edge = c - r - 5 * ui;
    for (int i = page.count - 1; i >= 0; --i) {
        const auto& pin = page.pins[i];
        double px, py;
        at(pin.x / 1024., pin.z / 1024., px, py);
        const double ax = px - c, ay = py - my;
        if (std::hypot(px - c, py - c) > edge) {
            if (side(pin.goal)) continue;
            // From her arrow out to the rim.
            const double len = std::max(1e-6, std::hypot(ax, ay)), ux = ax / len, uy = ay / len, h = ahead, bq = uy * h;
            double t = -bq + std::sqrt(std::max(0., bq * bq - h * h + edge * edge));
            // Due north the letter stands there already: a little nearer, in the same direction.
            const double apart = 8.5 * ui + size / 32. * 1.5 + 2;
            for (int n = 0; n < 60 && std::hypot(c + ux * t - nx, my + uy * t - ny) < apart; ++n) t -= ui;
            px = c + ux * t;
            py = my + uy * t;
        }
        guide::badge(L, int(std::lround(px)), int(std::lround(py)) + oy, int(std::max(5., size / 32.)), side(pin.goal));
    }
    if (g_marks_on && in_house(pose)) {
        trmap::MarkView mv;
        mv.cx = pose.x;
        mv.cz = pose.z;
        mv.ox = c;
        mv.oy = my;
        mv.ppu = scale / 1024;
        mv.rot = rot;
        mv.clip = c - 5.5;
        mv.lara_y = pose.y;
        mv.icon = std::min(11., std::max(5.5, size * .032));
        mv.now_ms = uint32_t(now);
        shortage::Hold look(g_lock, true);
        trmap::paint_marks(g_level, mv, out, size, size);
        look.done();
    }
    player(L, c, my + oy, pose.yaw * (6.283185307179586 / 65536.) - rot, std::max(12., size * .066));
    // Round, with a rim.
    const uint32_t ring = night ? 0x9c927c : 0xefe6cf;
    const double within = (R - rim - 1) * (R - rim - 1);
    for (int y = 0; y < size; ++y) for (int x = 0; x < size; ++x) {
        const double ax = x + .5 - c, ay = y + .5 - c, q2 = ax * ax + ay * ay;
        if (q2 < within) continue;
        uint32_t& p = out[size_t(y) * size + x];
        const double q = std::sqrt(q2);
        const float in = float(std::max(0., std::min(1., R - q + .5))), band = float(std::max(0., std::min(1., q - (R - rim) + .5)));
        if (in <= 0) { p = 0; continue; }
        uint32_t o = 0;
        for (int b = 0; b < 24; b += 8) o |= uint32_t(((p >> b & 255) * (1 - band) + (ring >> b & 255) * band) * in + .5f) << b;
        p = o | uint32_t(255 * in + .5f) << 24;
    }
    if (g.way.set && g.way.left >= 0) {                 // how far it still is
        const std::wstring w = far_away(g.way.left);
        const int tw = wide(L, w, L.f_small) / 2 + int(7 * ui), th = int(9.5 * ui);
        const bool south = ny > size - 40 * ui && std::abs(nx - c) < tw + 9 * ui;       // the N down there keeps its place
        const int y = oy + size - int((south ? 40 : 24) * ui);
        for (int j = -th; j <= th; ++j) for (int i = -tw; i <= tw; ++i) {
            const double q = std::hypot(std::max(0, std::abs(i) - (tw - th)), j);
            if (q < th) L.pix[size_t(y + j) * L.w + size_t(int(c) + i)] = 0xf00b121a;
        }
        text(L, w.c_str(), L.f_small, int(c), y, 1, RGB(222, 184, 255));
    }
    // The street's name, and under it the quarter's.
    if (near_.caption > .02f && cap > 8) {
        const int top = oy ? 0 : size, h1 = near_.under.empty() ? cap * 62 / 100 : cap - 4, y0 = oy ? cap - h1 - 4 : top + 4;
        const int need = std::max(wide(L, near_.name, L.f_big), wide(L, near_.under, L.f_small)) + int(22 * ui), w = std::min(L.w, need), x0 = (L.w - w) / 2;
        const uint32_t a = uint32_t(near_.caption * 214);
        const double q = 7 * ui;
        for (int y = 0; y < h1; ++y) for (int x = 0; x < w; ++x) {
            const double dx = std::max(0., std::max(q - x, x - (w - 1 - q))), dy = std::max(0., std::max(q - y, y - (h1 - 1 - q)));
            if (dx * dx + dy * dy <= q * q) L.pix[size_t(y0 + y) * L.w + size_t(x0 + x)] = a << 24 | (0x1a * a / 255) | (0x12 * a / 255) << 8 | (0x0b * a / 255) << 16;
        }
        const auto dim = [&](int v) { return int(v * near_.caption); };
        text(L, near_.name.c_str(), wide(L, near_.name, L.f_big) + int(12 * ui) > L.w ? L.f_small : L.f_big, L.w / 2, y0 + (near_.under.empty() ? h1 / 2 : h1 * 36 / 100), 1, RGB(dim(250), dim(244), dim(226)), near_.caption);
        if (!near_.under.empty()) text(L, near_.under.c_str(), L.f_small, L.w / 2, y0 + h1 * 76 / 100, 1, RGB(dim(186), dim(200), dim(208)), near_.caption);
    }
}
}  // namespace sheet
