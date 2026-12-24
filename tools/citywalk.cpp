// A walk through Kingsmere and the country before it for the ears alone: the game's own director and mixer, the real city file, no
// game and no picture, a stereo WAV for headphones.
//   citywalk CITY.TRC CITY.SND WALK.TXT OUT.WAV [land=GYM.LND] [cars=drive.trva] [quiet=1] [table=FILE]
// WALK.TXT, a command a line (positions in blocks of the plan, laras_home/city/growth.py, after `level` in blocks of the level;
// # begins a comment):
//   plan | level           what the numbers mean from here on
//   day 87                 days since 1 January 1997
//   hour 12 [run]          the wall clock; run: it goes on as in the game (a minute in three seconds)
//   bare 0|1               without shoes
//   rain R WET, wind W [FROM_X FROM_Z], snow COVER
//   at U V                 there at once
//   go U V SPEED [LOOK_U LOOK_V]        on foot, metres a second, looking ahead or at a point; steps are heard
//   drive U V KMH                       at the wheel of an ordinary car; with `six 1` before it, of the open one of 1935
//   sole N RING, inside 0..1 [TAIL ECHO]    what she stands on (citysound::Sole), behind Home's walls
//   say FILE.WAV GAIN                   somebody speaks over it all (22050 or 44100, mono or stereo)
//   room SHUT [NAME GAIN ...]           she is in a room of Kingsmere: how far it shuts the street out (city_rooms.cpp), and what goes on in it
//   bed FILE VOLUME | bed off           one of the .sound files' beds (OGG or WAV; volume in percent), through the mixer that plays them in the game
//   scene NAME                          from here to the next one: a row of the table: loudness of each part and of speech
//   stay SECONDS [LOOK_U LOOK_V]
//   fade SECONDS           down and up again: another day
//   car KIND SPEED U V U V ...          a car drives this way from now on: 0 petrol 1 cab 2 bus 3 motorcycle
//   knock U V MATTER IMPULSE MASS       something falls over there; shot NAME U V [GAIN]
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <sstream>
#include <string>
#include <vector>

#include "../src/city_data.h"
#include "../src/city_mix.h"
#include "../src/city_physics.h"
#include "../src/city_sound.h"
#include "../src/country_floor.h"
#include "../src/sound_mix.h"
#include "../src/vehicle_sound_bridge.h"

using namespace trmod;
namespace {
city::File file;
const void* section(const char* tag, size_t& bytes) { return file.get<uint8_t>(tag, bytes); }
constexpr int kStep = citymix::kRate / 30;
struct Driver { citysound::Car c; std::vector<float> way; float speed = 10; size_t at = 0; };

// The ear's own filter for the numbers (sound_kit.py's k_weight, as two one-poles), and sums of what went through it.
struct Loud {
    float a[2] = {}, b[2] = {};
    double sum = 0, best = 0, part = 0;
    size_t n = 0, m = 0;
    void add(const float* s, size_t frames) {
        for (size_t i = 0; i < frames; ++i) for (int c = 0; c < 2; ++c) {
            const float x = s[i * 2 + c];
            a[c] += .00851f * (x - a[c]);                   // 60 Hz
            const float h = x - a[c];
            b[c] += .1925f * (h - b[c]);                    // 1500 Hz
            const float y = h + .58f * (h - b[c]);
            part += double(y) * y;
            if (c && ++m == 5512) { sum += part; n += m; best = (std::max)(best, part / (m * 2)); part = 0; m = 0; }
        }
    }
    float db() const { return float(10 * std::log10((sum + part) / (std::max)(size_t(1), (n + m) * 2) / (32768. * 32768.) + 1e-12)); }
    float top() const { return float(10 * std::log10(best / (32768. * 32768.) + 1e-12)); }
};
struct Row { std::string name; Loud all, city, home, say, under; double bus[6] = {}; int steps = 0, most = 0; float peak = -99, limit = 0; };
country::Field field;

struct Walk {
    citysound::World w;
    citymix::Scene scene;
    citymix::Mixer mix;
    citymix::Bank bank;
    sound::Mixer home;                                  // the game's own rain falls from here
    sound::Bank empty;
    sound::State state;
    std::vector<int16_t> out;
    std::vector<Driver> cars;
    float x = 198, z = 294, gone = 0, volume = 1, master = 1;
    bool run = false;
    bool rode = false;
    double ms = 0, most = 0, mix_ms = 0, mix_most = 0;
    int steps = 0, spoke = 0;
    float kmh = 0, kmh_was = 0;
    bool six = false;                   // the open car of 1935
    double sum[6] = {};
    bool level = false, quiet = false;                  // positions: of the level; no lines every five seconds
    sound::Clip words; double word = -1; float words_gain = 1;
    std::vector<Row> row{Row{"-", {}, {}, {}, {}, {}}};
    int sole = 0; float ring = 0;
    float shut = 0;
    std::vector<std::pair<int, float>> loops;           // as rooms_hear() has them
    float feet_at(float x_, float hint, float z_) const {
        float up;
        if (z_ < 0 && country::height(field, x_ - 180.f * 1024, z_ + 488.f * 1024, up)) return up;
        return cityphys::ground(x_, hint, z_);
    }

    void step(float to_x, float to_z, float look_u, float look_v, float speed) {
        const float dx = to_x - x, dz = to_z - z;
        const float moved = std::hypot(dx, dz) * 1024;
        float from[3] = {x * 1024, 0, z * 1024};
        from[1] = feet_at(from[0], 3000, from[2]);
        x = to_x; z = to_z;
        float foot[3] = {x * 1024, 0, z * 1024};
        foot[1] = feet_at(foot[0], from[1] + 400, foot[2]);
        if (sole) citysound::sole(citysound::Sole(sole), ring);
        if (speed > 0 && !kmh) {
            const float stride = (.55f + .16f * speed) * cityphys::kUnits;
            gone += moved;
            if (gone > stride) { gone -= stride; citysound::foot(foot, (std::min)(1.f, .45f + speed * .1f)); }
        }
        w.ear[0] = foot[0]; w.ear[1] = foot[1] + 1.65f * cityphys::kUnits; w.ear[2] = foot[2];
        const float lx = look_u * 1024 - w.ear[0], lz = look_v * 1024 - w.ear[2], l = std::hypot(lx, lz);
        if (l > 40) for (int i = 0; i < 2; ++i) w.look[i] += .10f * ((i ? lz : lx) / l - w.look[i]);
        const float n = std::hypot(w.look[0], w.look[1]);
        w.look[0] /= n; w.look[1] /= n;
        w.minutes = w.hour * 60;
        if (run) { w.hour += 1.f / 5400; if (w.hour >= 24) { w.hour -= 24; ++w.day; } }
        std::vector<citysound::Car> list;
        for (Driver& d : cars) {
            if (d.at + 3 >= d.way.size()) continue;
            const float ax = d.way[d.at + 2] * 1024 - d.c.p[0], az = d.way[d.at + 3] * 1024 - d.c.p[2], a = std::hypot(ax, az), go = d.speed * cityphys::kPerStep;
            if (a < go) { d.at += 2; continue; }
            d.c.v[0] = ax / a * go; d.c.v[1] = 0; d.c.v[2] = az / a * go;
            for (int i = 0; i < 3; i += 2) d.c.p[i] += d.c.v[i];
            d.c.p[1] = feet_at(d.c.p[0], 6000, d.c.p[2]) + 200;
            list.push_back(d.c);
        }
        citysound::cars(list.data(), int(list.size()));
        cityphys::step(w.ear);
        w.volume = master;
        w.speech += ((word >= 0 ? 1.f : 0.f) - w.speech) * (word >= 0 ? .2f : .035f);
        citysound::step(w, scene);
        if (shut > 0) {
            for (int i = 0; i < scene.count; ++i) if (auto& v = scene.play[i]; v.bus == citymix::Beds) { v.gain *= 1 - .86f * shut; v.cut = (std::min)(v.cut, 20000.f * (1 - shut) + 700.f * shut); }
            scene.wind.low *= 1 - .8f * shut; scene.wind.body *= 1 - .95f * shut; scene.wind.howl *= 1 - .9f * shut;
            for (size_t i = 0; i < loops.size() && scene.count < citymix::kPlays; ++i) {
                const auto& g_ = bank.groups()[size_t(loops[i].first)];
                citymix::Play& v = scene.play[scene.count++];
                v = citymix::Play();
                v.key = 0x7A000000u + uint32_t(i); v.clip = uint16_t(g_.first); v.flags = citymix::Loop; v.bus = citymix::Things;
                v.gain = loops[i].second * g_.level; v.cut = 16000; v.side = i % 2 ? .3f : -.3f; v.ahead = .8f; v.send = .25f;
            }
        }
        const size_t at = out.size();
        out.resize(at + kStep * 2, 0);
        state.bank = &empty; state.tick = 1; state.level = 0; state.active = true; state.outside = w.indoors < .5f; state.rain = w.rain * master;
        state.speech = w.speech;
        state.eye = {w.ear[0] / 1024, w.ear[1] / 1024, w.ear[2] / 1024}; state.forward_x = w.look[0]; state.forward_z = w.look[1];
        if (kmh > 0) {                                      // five gears, as an ordinary saloon has them
            static const float top[5] = {45, 80, 115, 155, 210};
            int g_ = 0;
            while (g_ < 4 && kmh > top[g_] * .62f) ++g_;
            veh::AudioParams p;
            p.on = true; p.rpm = (std::max)(850.f, 6000 * kmh / top[g_]); p.redline = 6500; p.load = kmh > kmh_was + .01f ? .85f : kmh < kmh_was - .01f ? .05f : .30f + kmh / 400; kmh_was = kmh; p.speed = kmh / 3.6f * cityphys::kUnits / 30; p.top_speed = 380; p.gear = g_ + 1; p.model = 0;
            if (six) { p.timbre = veh::Timbre::OldSix; p.horn = veh::HornKind::Bulb; p.redline = 4200; p.top_speed = 440; static const float reach_[4] = {32, 56, 82, 115}; int q = 0; while (q < 3 && kmh > reach_[q] * .93f) ++q; p.gear = q + 1; p.rpm = 600 + 3600 * kmh / reach_[q]; }
            p.wet = w.wet;
            veh_audio::publish(p, state.eye.x + w.look[0] * 1.2f, state.eye.y, state.eye.z + w.look[1] * 1.2f);
        } else if (rode) veh_audio::reset();
        rode = kmh > 0;
        home.render(&out[at], kStep, state, 1);
        Row& r = row.back();
        std::vector<float> one(kStep * 2);
        const auto take = [&](Loud& to, const std::vector<int16_t>& was) { for (int i = 0; i < kStep * 2; ++i) one[size_t(i)] = float(out[at + size_t(i)]) - float(was.empty() ? 0 : was[size_t(i)]); to.add(one.data(), kStep); };
        take(r.home, {});
        std::vector<int16_t> before(out.begin() + ptrdiff_t(at), out.end());
        mix.render(&out[at], kStep, bank, scene, true);
        take(r.city, before);
        before.assign(out.begin() + ptrdiff_t(at), out.end());
        if (word >= 0) {
            take(r.under, {});
            const size_t n_ = sound::length(words);
            for (int i = 0; i < kStep; ++i, word += double(words.rate) / 44100) {
                const size_t k = size_t(word);
                if (k + 1 >= n_) { word = -1; break; }
                for (int c = 0; c < 2; ++c) {
                    const int ch = words.channels == 2 ? c : 0;
                    const float a = words.pcm[k * words.channels + ch], b = words.pcm[(k + 1) * words.channels + ch];
                    int16_t& o = out[at + size_t(i) * 2 + size_t(c)];
                    o = int16_t((std::max)(-32768.f, (std::min)(32767.f, float(o) + (a + (b - a) * float(word - double(k))) * words_gain)));
                }
            }
            take(r.say, before);
        }
        take(r.all, {});
        const auto m = mix.meter();
        for (int i = 0; i < 6; ++i) r.bus[i] += std::pow(10., m.rms[i] / 10.);
        ++r.steps; r.peak = (std::max)(r.peak, m.peak); r.limit = (std::min)(r.limit, m.reduced); r.most = (std::max)(r.most, m.voices);
        for (int i = 0; i < 6; ++i) sum[i] += std::pow(10., m.rms[i] / 10.);
        mix_ms += m.ms; mix_most = (std::max)(mix_most, double(m.ms));
        if (++steps % 150 == 0) {
            const auto s = citysound::stats();
            most = (std::max)(most, double(s.most)); ms += s.ms; ++spoke;
            const auto db = [&](int i) { return 10 * std::log10(sum[i] / 150 + 1e-12); };
            if (!quiet) printf("%5.0f s %5.2f h %5.1f %5.1f  %2d/%2d/%2d  %.3f ms (%.3f) mix %.2f  dB beds %3.0f things %3.0f feet %3.0f road %3.0f echo %3.0f wind %3.0f  %s| %s\n", steps / 30., w.hour, x, z,
                   s.shots, s.hums, s.plays, s.ms, s.most, m.ms, db(0), db(1), db(2), db(3), db(4), db(5), s.beds, s.loud);
            for (double& q : sum) q = 0;
        }
    }
};
}

int main(int argc, char** argv) {
    if (argc < 5) { puts("citywalk CITY.TRC CITY.SND WALK.TXT OUT.WAV"); return 2; }
    static Walk k;
    std::string why;
    const std::string name = argv[1];
    if (!file.load(std::wstring(name.begin(), name.end()).c_str(), why)) { printf("%s: %s\n", argv[1], why.c_str()); return 1; }
    FILE* f = nullptr;
    if (fopen_s(&f, argv[2], "rb") || !f) { puts("no bank"); return 1; }
    fseek(f, 0, SEEK_END);
    std::vector<uint8_t> raw(size_t(ftell(f)));
    fseek(f, 0, SEEK_SET);
    if (fread(raw.data(), 1, raw.size(), f) != raw.size()) return 1;
    fclose(f);
    if (!k.bank.load(raw.data(), raw.size(), why) || !cityphys::load(&section, why) || !citysound::open(&section, why)) { printf("%s\n", why.c_str()); return 1; }
    citysound::bank(&k.bank);
    std::string table;
    const auto whole = [&](const char* path, std::vector<uint8_t>& to) {
        FILE* q = nullptr;
        if (fopen_s(&q, path, "rb") || !q) { printf("cannot read %s\n", path); return false; }
        fseek(q, 0, SEEK_END); to.resize(size_t(ftell(q))); fseek(q, 0, SEEK_SET);
        const bool ok = fread(to.data(), 1, to.size(), q) == to.size();
        fclose(q);
        return ok;
    };
    for (int i = 5; i < argc; ++i) {
        const std::string a = argv[i];
        std::vector<uint8_t> b;
        if (a.compare(0, 5, "land=") == 0 && whole(argv[i] + 5, b)) {
            uint32_t phd = 0;
            if (b.size() > 28) memcpy(&phd, b.data() + 24, 4);
            if (const char* no = country::parse(b.data(), b.size(), phd, field)) printf("no country: %s\n", no);
            citysound::land(&field);
        } else if (a.compare(0, 5, "cars=") == 0 && whole(argv[i] + 5, b)) { if (!k.empty.drive.decode(b)) puts("no recordings of cars"); }
        else if (a.compare(0, 6, "table=") == 0) table = a.substr(6);
        else if (a == "quiet=1") k.quiet = true;
    }
    if (fopen_s(&f, argv[3], "r") || !f) { puts("no walk"); return 1; }
    char line[512];
    while (fgets(line, sizeof line, f)) {
        if (char* c = strchr(line, '#')) *c = 0;
        std::istringstream in(line);
        std::string op, word;
        if (!(in >> op)) continue;
        if (op == "at" || op == "go" || op == "stay" || op == "fade") k.kmh = 0;               // she has got out
        const float px = k.x + k.w.look[0] * 20, pz = k.z + k.w.look[1] * 20;
        const float du = k.level ? 180.f : 0.f, dv = k.level ? -488.f : 0.f;
        if (op == "plan") k.level = false;
        else if (op == "level") k.level = true;
        else if (op == "scene") {
            in >> word;
            k.row.push_back(Row{word, {}, {}, {}, {}, {}});
        } else if (op == "room") {
            in >> k.shut;
            k.loops.clear();
            float g_;
            while (in >> word >> g_) { const int i = k.bank.find(word.c_str()); if (i < 0) printf("no such loop: %s\n", word.c_str()); else k.loops.push_back({i, g_}); }
        } else if (op == "bed") {
            float volume = 100;
            in >> word >> volume;
            k.empty.entries.clear();
            std::vector<uint8_t> b;
            sound::Entry e;
            std::string no;
            if (word != "off" && whole(word.c_str(), b)) {
                sound::Clip c;
                if (!(sound::is_ogg(b) ? sound::decode_ogg(std::move(b), c, no) : sound::decode_wav(b, c, no))) printf("cannot play %s: %s\n", word.c_str(), no.c_str());
                else { e.id = "walk"; e.bed = true; e.volume = volume / 100; e.fade = 300; e.where = {"everywhere"}; e.clips.push_back(std::move(c)); k.empty.entries.push_back(std::move(e)); }
            }
            k.home.silence(&k.empty);
        } else if (op == "sole") in >> k.sole >> k.ring;
        else if (op == "inside") in >> k.w.indoors >> k.w.tail >> k.w.echo;
        else if (op == "say") {
            std::vector<uint8_t> b;
            in >> word >> k.words_gain;
            std::string no;
            if (whole(word.c_str(), b) && sound::decode_wav(b, k.words, no)) k.word = 0; else printf("cannot say %s %s\n", word.c_str(), no.c_str());
        } else if (op == "day") in >> k.w.day;
        else if (op == "hour") { in >> k.w.hour; k.run = bool(in >> word); }
        else if (op == "rain") in >> k.w.rain >> k.w.wet;
        else if (op == "six") in >> k.six;
        else if (op == "wind") { in >> k.w.wind; float a, b; if (in >> a >> b) { const float n = std::hypot(a, b); k.w.from[0] = a / n; k.w.from[1] = b / n; } }
        else if (op == "snow") in >> k.w.cover;
        else if (op == "bare") in >> k.w.barefoot;
        else if (op == "at") { in >> k.x >> k.z; k.x += du; k.z += dv; }
        else if (op == "go" || op == "drive") {
            float u, v, speed, a = 0, b = 0;
            in >> u >> v >> speed;
            u += du; v += dv;
            if (op == "drive") {                            // she takes her time to get there: so many seconds from one speed to the other
                const float aim = speed;
                float du_ = u - k.x, dv_ = v - k.z, left = std::hypot(du_, dv_);
                k.kmh = (std::max)(k.kmh, 6.f);
                while (left > .3f) {
                    k.kmh += (std::max)(-.55f, (std::min)(.30f - k.kmh * .0016f, aim - k.kmh));
                    const float go = (std::min)(left, k.kmh / 3.6f / 30 * cityphys::kUnits / 1024);
                    k.step(k.x + du_ / left * go, k.z + dv_ / left * go, u + du_ / left * 20, v + dv_ / left * 20, k.kmh / 3.6f);
                    du_ = u - k.x; dv_ = v - k.z; left = std::hypot(du_, dv_);
                }
                continue;
            }
            const bool look = bool(in >> a >> b);
            a += du; b += dv;
            const float x0 = k.x, z0 = k.z, l = std::hypot(u - x0, v - z0) * 1024 / cityphys::kUnits;
            const int n = (std::max)(1, int(l / speed * 30));
            for (int i = 1; i <= n; ++i) {
                const float q = float(i) / n;
                k.step(x0 + (u - x0) * q, z0 + (v - z0) * q, look ? a : u + (u - x0), look ? b : v + (v - z0), speed);
            }
        } else if (op == "stay") {
            float s, a = px, b = pz;
            in >> s;
            if (in >> a >> b) { a += du; b += dv; } else { a = px; b = pz; }
            for (int i = 0; i < int(s * 30); ++i) k.step(k.x, k.z, a, b, 0);
        } else if (op == "fade") {
            float s;
            in >> s;
            for (int i = 0; i < int(s * 15); ++i) { k.master = (std::max)(0.f, 1 - i / (s * 15) * 1.1f); k.step(k.x, k.z, px, pz, 0); }
            k.master = 1;
        } else if (op == "car") {
            Driver d;
            int kind;
            in >> kind >> d.speed;
            d.c = citysound::Car();
            float q;
            while (in >> q) d.way.push_back(q + (d.way.size() % 2 ? dv : du));
            d.c.id = uint32_t(k.cars.size() + 1); d.c.kind = uint8_t(kind); d.c.load = .5f;
            if (d.way.size() >= 4) { d.c.p[0] = d.way[0] * 1024; d.c.p[2] = d.way[1] * 1024; k.cars.push_back(d); }
        } else if (op == "knock") {
            float u, v, impulse, mass; int matter;
            in >> u >> v >> matter >> impulse >> mass;
            u += du; v += dv;
            const float at[3] = {u * 1024, k.feet_at(u * 1024, 6000, v * 1024), v * 1024};
            citysound::hit(at, uint8_t(matter), impulse, mass, false);
        } else if (op == "shot") {
            float u, v, gain = 1;
            in >> word >> u >> v;
            in >> gain;
            u += du; v += dv;
            const float at[3] = {u * 1024, k.feet_at(u * 1024, 6000, v * 1024) + 600, v * 1024};
            if (!citysound::play(word.c_str(), at, gain)) printf("not heard: %s\n", word.c_str());
        } else printf("? %s\n", op.c_str());
    }
    fclose(f);
    if (fopen_s(&f, argv[4], "wb") || !f) { puts("cannot write"); return 1; }
    const uint32_t n = uint32_t(k.out.size() * 2), h[] = {36 + n, 0, 0, 16, 1 | 2 << 16, citymix::kRate, citymix::kRate * 4, 4 | 16 << 16, 0, n};
    char head[44];
    memcpy(head, "RIFF", 4); memcpy(head + 4, &h[0], 4); memcpy(head + 8, "WAVEfmt ", 8); memcpy(head + 16, &h[3], 20); memcpy(head + 36, "data", 4); memcpy(head + 40, &n, 4);
    fwrite(head, 1, 44, f);
    fwrite(k.out.data(), 2, k.out.size(), f);
    fclose(f);
    if (!table.empty() && !fopen_s(&f, table.c_str(), "w") && f) {
        fprintf(f, "%-26s %5s %6s %6s | %6s %6s | %5s %5s %5s %5s %5s %5s | %6s %6s %6s | %5s %5s %3s\n", "scene", "s", "all", "top", "city", "home", "beds", "thing", "feet", "road", "echo", "wind",
                "speech", "over", "", "peak", "limit", "v");
        for (const Row& r : k.row) {
            if (!r.steps) continue;
            const auto b = [&](int i) { return 10 * std::log10(r.bus[i] / r.steps + 1e-12); };
            const float say = r.say.n ? r.say.db() : -99.f, noise = r.under.db();
            fprintf(f, "%-26s %5.0f %6.1f %6.1f | %6.1f %6.1f | %5.0f %5.0f %5.0f %5.0f %5.0f %5.0f | %6.1f %6.1f %6s | %5.1f %5.1f %3d\n", r.name.c_str(), r.steps / 30., r.all.db(), r.all.top(), r.city.db(),
                    r.home.db(), b(0), b(1), b(2), b(3), b(4), b(5), say, say > -90 ? say - noise : 0.f, "", r.peak, r.limit, r.most);
        }
        fclose(f);
    }
    printf("%.1f s of sound; the director %.3f ms a step, at most %.3f; the mixer %.3f ms for a step of 33, at most %.2f\n", k.steps / 30., k.ms / (std::max)(1, k.spoke), k.most,
           k.mix_ms / (std::max)(1, k.steps), k.mix_most);
    citysound::close();
    cityphys::close();
    return 0;
}
