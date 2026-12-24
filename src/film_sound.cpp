#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include "film_sound.h"
#include "shortage.h"
#include "vorbis.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cmath>
#include <condition_variable>
#include <cstdio>
#include <cstring>
#include <map>
#include <memory>
#include <mutex>
#include <set>
#include <sstream>
#include <thread>
#include <vector>

namespace trmod {
void log(const char* text, ...);
namespace filmsound {
namespace {
constexpr int kRate = 44100, kVoices = 40, kOrders = 64;
constexpr size_t kMost = 180 * 44100 * 4;                  // bytes of the longest sound, unpacked: three minutes, stereo
constexpr uint32_t kSeam = 2048;                            // frames at either end of a packed loop that only the packing has needed

struct Clip {                                               // never changes once it is unpacked
    std::vector<int16_t> pcm;                               // stereo
    uint32_t frames = 0;
    double rate = 1;                                        // its frames to one of ours
    bool loop = false;
};
struct Name {
    bool loop = false, shot = false;
    float volume = 1;
    std::vector<int> sfx;
    std::vector<std::shared_ptr<const Clip>> take;          // once they are there
    enum : uint8_t { Cold, Asked, There, Gone } state = Cold;
    int last = -1;
};
struct Order {                                              // from the game's thread to the audio thread
    enum Kind : uint8_t { Start, Gain, Hush } kind = Start;
    const Clip* clip = nullptr;
    uint32_t id = 0, family = 0, called = 0;                // called: its name; Hush without one: all of them
    float gain = 1, left = 1, right = 1, width = 1, dull = 1, late = 0;       // late: seconds that have gone by since it was asked for
    bool loop = false, music = false;
};
struct Want { std::string name; float gain = 1, at[3] = {}; bool placed = false, music = false; ULONGLONG since = 0; };

// ---- the game's side
std::mutex g_gate;
std::condition_variable g_call;
std::thread& g_reader = *new std::thread;                   // (never destroyed: one that still runs when the DLL goes would end the process with an error)
bool g_stop = false, g_over = false;
std::wstring g_folder, g_sfx;
std::map<std::string, Name> g_names;
std::vector<std::string> g_queue;                           // for the reader
std::vector<Want> g_wants;                                  // asked for before they were unpacked
std::set<std::string> g_missing;
struct Bed { std::string name; uint32_t id = 0; bool shot = false; ULONGLONG cut = 0; };
std::map<uint32_t, Bed> g_beds;                             // by family: which one lies there now, and its voice; cut: since when nobody has asked for it
uint32_t g_ids = 0, g_dice = 0x1996u;
int g_played = 0, g_late = 0;

// ---- between the two
std::array<Order, kOrders * 2> g_orders;
std::atomic<unsigned> g_in{0}, g_out{0};
std::atomic<float> g_volume{1}, g_music{1}, g_words{0};
std::atomic<bool> g_paused{false}, g_on{false};
std::atomic<float> g_fall{0};                               // how much a frame the film falls after end(); 0: it runs
std::atomic<int> g_sounding{0};
std::atomic<ULONGLONG> g_beat{0};                          // when the film last went on. Stands the game (its window put away, a menu), the film's clock stands, and so does this

// ---- the audio thread's own
struct Voice {
    const Clip* clip = nullptr;
    double at = 0;
    uint32_t id = 0, family = 0, called = 0;
    float gain = 0, want = 0, slope = 0, left = 1, right = 1, width = 1, dull = 1, low[2] = {};
    bool loop = false, music = false, leaving = false;
};
std::array<Voice, kVoices> g_voice;
float g_share = 0, g_level = 0, g_stand = 1, g_aside = 0;  // how much of the picture the film has; the film's own level; still or not; words
float g_vol = 1, g_mus = 1;

uint32_t hash(const std::string& s) {
    uint32_t h = 2166136261u;
    for (char c : s) h = (h ^ uint8_t(c)) * 16777619u;
    return h ? h : 1;
}
uint32_t family_of(const std::string& name) { return hash(name.substr(0, name.find('_'))); }
bool whole(const std::wstring& path, std::vector<uint8_t>& out) {
    FILE* f = nullptr;
    if (_wfopen_s(&f, path.c_str(), L"rb") || !f) return false;
    fseek(f, 0, SEEK_END);
    const long n = ftell(f);
    fseek(f, 0, SEEK_SET);
    out.resize(n > 0 ? size_t(n) : 0);
    const bool good = n > 0 && fread(out.data(), 1, out.size(), f) == out.size();
    fclose(f);
    return good;
}
// A RIFF file with sixteen bits, one ear or two, at any rate.
std::shared_ptr<const Clip> unpack(const uint8_t* d, size_t n, bool loop) {
    if (n < 44 || memcmp(d, "RIFF", 4) || memcmp(d + 8, "WAVE", 4)) return nullptr;
    unsigned form = 0, ears = 0, rate = 0, bits = 0;
    for (size_t q = 12; q + 8 <= n;) {
        uint32_t m;
        memcpy(&m, d + q + 4, 4);
        const size_t body = q + 8, left = n - body;
        if (!memcmp(d + q, "fmt ", 4) && m >= 16 && left >= 16) {
            uint16_t s[2], b;
            memcpy(s, d + body, 4); memcpy(&rate, d + body + 4, 4); memcpy(&b, d + body + 14, 2);
            form = s[0]; ears = s[1]; bits = b;
        } else if (!memcmp(d + q, "data", 4)) {
            if ((form != 1 && form != 0xFFFE) || bits != 16 || ears < 1 || ears > 2 || rate < 8000 || rate > 96000) return nullptr;
            const size_t bytes = (std::min)((std::min)(size_t(m), left), kMost), frames = bytes / (2 * ears);
            if (frames < 32) return nullptr;
            auto c = std::make_shared<Clip>();
            c->frames = uint32_t(frames); c->rate = double(rate) / kRate; c->loop = loop;
            c->pcm.resize(frames * 2);
            for (size_t i = 0; i < frames; ++i) for (unsigned e = 0; e < 2; ++e) memcpy(&c->pcm[i * 2 + e], d + body + (i * ears + (ears == 2 ? e : 0)) * 2, 2);
            return c;
        }
        if (size_t(m) + (m & 1) > left) return nullptr;
        q = body + m + (m & 1);
    }
    return nullptr;
}
// The same out of an Ogg Vorbis stream. A loop has been packed with kSeam frames of itself before and after: they are cut off, and the seam is whole.
std::shared_ptr<const Clip> unpack_ogg(const uint8_t* d, size_t n, bool loop) {
    if (n < 64 || n > kMost || memcmp(d, "OggS", 4)) return nullptr;
    int code = 0;
    const std::unique_ptr<stb_vorbis, void (*)(stb_vorbis*)> v(stb_vorbis_open_memory(d, int(n), &code, nullptr), [](stb_vorbis* p) { if (p) stb_vorbis_close(p); });
    if (!v) return nullptr;
    const stb_vorbis_info info = stb_vorbis_get_info(v.get());
    const uint32_t frames = stb_vorbis_stream_length_in_samples(v.get()), skip = loop ? kSeam : 0;
    if (info.channels < 1 || info.channels > 2 || info.sample_rate < 8000 || info.sample_rate > 96000 || frames < 32 + 2 * skip || size_t(frames) * 4 > kMost + 8 * size_t(kSeam)) return nullptr;
    std::vector<int16_t> all(size_t(frames) * 2);
    size_t got = 0;
    while (got < frames) {
        const int k = stb_vorbis_get_samples_short_interleaved(v.get(), 2, all.data() + got * 2, int((frames - got) * 2));      // one ear comes out as two
        if (k <= 0) break;
        got += size_t(k);
    }
    if (got * 10 < size_t(frames) * 9) return nullptr;
    auto c = std::make_shared<Clip>();
    c->frames = frames - 2 * skip; c->rate = double(info.sample_rate) / kRate; c->loop = loop;
    if (skip) c->pcm.assign(all.begin() + skip * 2, all.end() - ptrdiff_t(skip * 2)); else c->pcm.swap(all);
    return c;
}
// The player's own samples: a table of 256 numbers, then one RIFF file after the other.
void from_game(const std::vector<int>& numbers, bool loop, std::vector<std::shared_ptr<const Clip>>& out) {
    std::vector<uint8_t> d;
    if (g_sfx.empty() || !whole(g_sfx, d) || d.size() < 600) return;
    int16_t row[256];
    memcpy(row, d.data(), sizeof row);
    std::vector<std::pair<size_t, size_t>> riff;
    for (size_t q = 512; q + 8 <= d.size() && !memcmp(&d[q], "RIFF", 4);) {
        uint32_t m;
        memcpy(&m, &d[q + 4], 4);
        const size_t n = (std::min)(size_t(m) + 8, d.size() - q);
        riff.push_back({q, n});
        q += n;
    }
    for (int k : numbers) {
        if (k < 0 || k > 255 || row[k] < 0) continue;
        int next = int(riff.size());
        for (int16_t r : row) if (r > row[k]) next = (std::min)(next, int(r));
        for (int j = row[k]; j < next && j < int(riff.size()); ++j) if (auto c = unpack(&d[riff[size_t(j)].first], riff[size_t(j)].second, loop)) out.push_back(c);
    }
}
void read_all() {
    for (;;) {
        std::string name;
        bool loop = false;
        std::vector<int> sfx;
        std::wstring folder;
        {
            std::unique_lock<std::mutex> hold(g_gate);
            if (!g_call.wait_for(hold, std::chrono::seconds(2), [] { return g_stop || !g_queue.empty(); })) {
                // The film is over and nobody is in its files any more: they go. No order can come while the gate is held.
                if (g_over && !g_on.load() && !g_sounding.load() && g_in.load() == g_out.load()) {
                    for (auto& n : g_names) if (n.second.state == Name::There) { n.second.take.clear(); n.second.state = Name::Cold; n.second.last = -1; }
                    g_over = false;
                }
                continue;
            }
            if (g_stop) return;
            name = g_queue.front();
            g_queue.erase(g_queue.begin());
            const Name& n = g_names[name];
            loop = n.loop; sfx = n.sfx; folder = g_folder;
        }
        std::vector<std::shared_ptr<const Clip>> take;
        shortage::spare(shortage::Sounds, [&] {             // no memory for it: it is not there
        if (!sfx.empty()) from_game(sfx, loop, take);
        else {
            const std::wstring base = folder + L"\\" + std::wstring(name.begin(), name.end());
            std::vector<uint8_t> d;
            // A WAV goes before the packed one: so that somebody at work need only put his beside it.
            const auto one = [&](const std::wstring& path) {
                const bool wav = whole(path + L".wav", d);
                if (!wav && !whole(path + L".ogg", d)) return false;
                if (auto c = wav ? unpack(d.data(), d.size(), loop) : unpack_ogg(d.data(), d.size(), loop)) take.push_back(c);
                return true;
            };
            one(base);
            for (int k = 1; k < 13 && one(base + L"_" + std::to_wstring(k)); ++k) {}
        }
        });
        const std::lock_guard<std::mutex> hold(g_gate);
        Name& n = g_names[name];
        n.state = take.empty() ? Name::Gone : Name::There;
        n.take.swap(take);
        if (n.state == Name::Gone && g_missing.insert(name).second) log("film: no sound called %s", name.c_str());
    }
}
void list(const std::vector<uint8_t>& text) {               // sounds.txt, with g_gate held
    std::istringstream all(std::string(text.begin(), text.end()));
    for (std::string line; std::getline(all, line);) {
        std::istringstream w(line.substr(0, line.find('#')));
        std::string name, k;
        if (!(w >> name)) continue;
        Name& n = g_names[name];
        while (w >> k) {
            if (k == "loop") n.loop = true;
            else if (k == "shot") n.shot = true;
            else if (k == "vol") { float v; if (w >> v) n.volume = (std::max)(0.f, (std::min)(4.f, v)); }
            else if (k == "sfx") { int v; while (w >> v) n.sfx.push_back(v); w.clear(); }
        }
    }
}
bool safe(const std::string& s) {                           // a name, not a way through the disk
    if (s.empty() || s.size() > 40) return false;
    for (char c : s) if (!(c >= 'a' && c <= 'z') && !(c >= '0' && c <= '9') && c != '_') return false;
    return true;
}
void ask(const std::string& name) {                         // with g_gate held
    Name& n = g_names[name];
    if (n.state != Name::Cold) return;
    if (!g_reader.joinable()) g_reader = std::thread([] { while (!shortage::spare(shortage::Sounds, &read_all)) Sleep(500); });
    g_queue.push_back(name);
    n.state = Name::Asked;
    g_call.notify_one();
}
bool send(const Order& o) {
    const unsigned w = g_in.load(std::memory_order_relaxed);
    if (w - g_out.load(std::memory_order_acquire) >= unsigned(kOrders)) return false;
    g_orders[w % g_orders.size()] = o;
    g_in.store(w + 1, std::memory_order_release);
    return true;
}
// A film runs, with g_gate held. One that has ended may be falling still: what it left lying would go on under this one.
void runs() {
    if (g_fall.exchange(0) > 0) { Order o; o.kind = Order::Hush; send(o); }
    g_beat = GetTickCount64();
    g_on = true;
}
// With g_gate held, and the clip there.
void start(const Want& q) {
    Name& n = g_names[q.name];
    Order o;
    const float gain = q.gain * n.volume;
    o.loop = n.loop; o.music = q.music;
    o.family = n.loop && !q.music ? family_of(q.name) : 0;
    o.gain = gain; o.called = hash(q.name);
    if (q.music || n.loop) o.late = float(GetTickCount64() - q.since) * .001f;      // it had to be unpacked first: it is where it would have been, and stays with the picture
    if (o.family) {
        auto& b = g_beds[o.family];
        if (b.name == q.name && b.id) { o.kind = Order::Gain; o.id = b.id; b.cut = 0; if (gain <= 0) b = {}; send(o); return; }      // it goes on
        if (gain <= 0) return;
    } else if (gain <= 0 && !q.music) { o.kind = Order::Hush; send(o); return; }
    int k = 0;
    const int many = int(n.take.size());
    if (many > 1) {
        g_dice ^= g_dice << 13; g_dice ^= g_dice >> 17; g_dice ^= g_dice << 5;
        k = int(g_dice % unsigned(n.last < 0 ? many : many - 1));
        if (n.last >= 0 && k >= n.last) ++k;
    }
    n.last = k;
    o.clip = n.take[size_t(k)].get();
    o.id = ++g_ids;
    if (q.placed) {
        const float side = q.at[0], up = q.at[1], on = q.at[2], d = std::sqrt(side * side + up * up + on * on) + 1e-3f, p = (std::max)(-1.f, (std::min)(1.f, side / d * .85f));
        o.left = std::sqrt(.5f * (1 - p)) * 1.41421356f; o.right = std::sqrt(.5f * (1 + p)) * 1.41421356f;
        o.width = (std::min)(1.f, 1.5f / (d + 1));                       // from far off it is a point, and the air keeps its edge
        o.dull = 1 / (1 + d / 90) * (on < 0 ? .75f : 1.f);
    }
    if (!send(o)) return;
    if (o.family) g_beds[o.family] = {q.name, o.id, n.shot, 0};
    ++g_played;
}
}  // namespace

void open(const wchar_t* folder, const wchar_t* sfx) {
    const std::lock_guard<std::mutex> hold(g_gate);
    g_folder = folder ? folder : L"";
    g_sfx = sfx ? sfx : L"";
    g_names.clear(); g_missing.clear(); g_queue.clear(); g_wants.clear(); g_beds.clear();
    std::vector<uint8_t> d;
    if (whole(g_folder + L"\\sounds.txt", d)) { list(d); log("film: %d sounds have a line in sounds.txt", int(g_names.size())); }
}
void close() {
    {
        const std::lock_guard<std::mutex> hold(g_gate);
        g_stop = true;
        g_call.notify_all();
    }
    if (g_reader.joinable()) g_reader.join();
    const std::lock_guard<std::mutex> hold(g_gate);
    g_stop = false;
    g_queue.clear(); g_wants.clear(); g_beds.clear();       // what is unpacked stays: the audio thread may be in it
    for (auto& n : g_names) if (n.second.state == Name::Asked) n.second.state = Name::Cold;
}
void ready(const std::string& name) {
    if (!safe(name) || name == "silence") return;
    const std::lock_guard<std::mutex> hold(g_gate);
    if (!g_folder.empty()) ask(name);
}
bool play(const std::string& name, float gain, const float* at, bool music) {
    const std::lock_guard<std::mutex> hold(g_gate);
    if (!safe(name) || g_folder.empty() || !std::isfinite(gain)) return false;
    if (name == "silence") {                                // everything, music and all; what is to be there afterwards is named again
        Order o;
        o.kind = Order::Hush;
        g_wants.clear(); g_beds.clear();
        return send(o);
    }
    ask(name);
    if (g_names[name].state == Name::Gone) return false;
    Want q;
    q.name = name; q.gain = (std::max)(0.f, (std::min)(4.f, gain)); q.music = music; q.since = GetTickCount64();
    if (at && std::isfinite(at[0] + at[1] + at[2])) { memcpy(q.at, at, sizeof q.at); q.placed = true; }
    g_over = false;
    runs();
    if (q.gain <= 0) for (size_t i = g_wants.size(); i-- > 0;) if (g_wants[i].name == name) g_wants.erase(g_wants.begin() + ptrdiff_t(i));      // it need not begin at all
    if (g_names[name].state == Name::There) start(q); else g_wants.push_back(q);
    return true;
}
void step(bool paused, float volume, float music, float words) {
    const auto unit = [](float v) { return std::isfinite(v) ? (std::max)(0.f, (std::min)(1.f, v)) : 0.f; };
    g_volume = unit(volume); g_music = unit(music); g_words = unit(words); g_paused = paused;
    const std::lock_guard<std::mutex> hold(g_gate);
    runs();
    for (auto& b : g_beds) if (b.second.id && b.second.cut && GetTickCount64() - b.second.cut > 120) {       // the new shot did not want it
        Order o;
        o.kind = Order::Gain; o.id = b.second.id; o.gain = 0;
        send(o);
        b.second = {};
    }
    for (size_t i = 0; i < g_wants.size();) {
        const Want q = g_wants[i];
        const Name& n = g_names[q.name];
        if (n.state == Name::Asked) { ++i; continue; }
        g_wants.erase(g_wants.begin() + ptrdiff_t(i));
        if (n.state != Name::There) continue;
        // A blow that comes a quarter of a second after its picture is worse than none.
        if (!n.loop && !q.music && GetTickCount64() - q.since > 250) { ++g_late; log("film: %s was not unpacked in time", q.name.c_str()); continue; }
        start(q);
    }
}
void cut() {
    const std::lock_guard<std::mutex> hold(g_gate);
    for (auto& b : g_beds) if (b.second.id && b.second.shot) b.second.cut = GetTickCount64();
}
void end(int ms) {
    const std::lock_guard<std::mutex> hold(g_gate);
    g_wants.clear(); g_beds.clear();
    g_over = true;
    if (g_on.load()) g_fall = 1.f / (float((std::max)(ms, 20)) * .001f * kRate);
}
bool on() { return g_on.load(); }
bool settled() {
    const std::lock_guard<std::mutex> hold(g_gate);
    for (const auto& n : g_names) if (n.second.state == Name::Asked) return false;
    return true;
}
std::string story() {
    const std::lock_guard<std::mutex> hold(g_gate);
    size_t bytes = 0;
    int there = 0;
    for (const auto& n : g_names) for (const auto& c : n.second.take) { bytes += c->pcm.size() * 2; ++there; }
    char t[256];
    sprintf_s(t, "%s, %d takes unpacked (%.1f MB), %d played, %d too late, %d missing, %d sounding", g_on.load() ? "a film runs" : "no film", there, double(bytes) / 1048576, g_played, g_late, int(g_missing.size()),
              g_sounding.load());
    return t;
}

void render(int16_t* out, int frames) {
    const unsigned all = g_in.load(std::memory_order_acquire);          // before g_on: who has sent an order has set that first
    const bool film = g_on.load(std::memory_order_acquire);
    if (!film && g_share <= 0) { g_out.store(all, std::memory_order_release); return; }
    float fall = g_fall.load();
    for (unsigned r = g_out.load(std::memory_order_relaxed); r != all; ++r) {
        const Order& o = g_orders[r % g_orders.size()];
        if (o.kind == Order::Gain) {
            // Another loudness: the wind sinks, it is not turned down. An end: 300 ms.
            for (Voice& v : g_voice) if (v.clip && v.id == o.id && !v.leaving) { v.want = o.gain; v.slope = (std::max)(std::fabs(v.want - v.gain), .001f) / ((o.gain > 0 ? .8f : .3f) * kRate); if (o.gain <= 0) v.leaving = true; }
        } else if (o.kind == Order::Hush) {
            for (Voice& v : g_voice) if (v.clip && (!o.called || (v.called == o.called && !v.loop && !v.music))) { v.leaving = true; v.want = 0; v.slope = (std::max)(v.gain, .01f) / (.06f * kRate); }
        } else {
            // Whom it takes over from.
            if (o.family || o.music) for (Voice& v : g_voice) if (v.clip && (o.music ? v.music : v.family == o.family)) { v.leaving = true; v.want = 0; v.slope = (std::max)(v.gain, .01f) / ((!o.music ? .3f : o.gain > 0 ? .4f : .06f) * kRate); }
            Voice* to = nullptr;
            for (Voice& v : g_voice) if (!v.clip) { to = &v; break; }
            if (!to) for (Voice& v : g_voice) if (!v.loop && !v.music && (!to || v.gain * float(v.clip->frames - v.at) < to->gain * float(to->clip->frames - to->at))) to = &v;
            if (to && o.clip && (!o.music || o.gain > 0)) {
                *to = Voice();
                to->clip = o.clip; to->id = o.id; to->family = o.family; to->called = o.called; to->loop = o.loop; to->music = o.music;
                to->want = o.gain; to->left = o.left; to->right = o.right; to->width = o.width; to->dull = o.dull;
                if (o.late > .02f && o.clip->frames) {
                    to->at = double(o.late) * kRate * o.clip->rate;
                    if (o.loop) to->at = std::fmod(to->at, double(o.clip->frames)); else to->at = (std::min)(to->at, double(o.clip->frames - 1));
                }
                if (o.loop && !o.music) to->slope = o.gain / (.3f * kRate);
                else if (to->at > 0) to->slope = o.gain / (.08f * kRate);        // into the middle of a piece: not with a click
                else to->gain = o.gain;                                          // a blow is there at once
            }
        }
        g_out.store(r + 1, std::memory_order_release);
    }
    const float vol = g_volume.load(), mus = g_music.load(), words = g_words.load();
    const float still = g_paused.load() || (fall <= 0 && GetTickCount64() - g_beat.load() > 500) ? 0.f : 1.f;
    int sounding = 0;
    for (int i = 0; i < frames; ++i) {
        // The film takes the ear over from the game in a tenth of a second and gives it back as fast as end() said.
        if (fall > 0) { g_share = (std::max)(0.f, g_share - fall); } else g_share = (std::min)(1.f, g_share + 1.f / 4410);
        g_level = g_share;
        g_stand += (still - g_stand) * .003f;
        g_aside += (words - g_aside) * .0004f;
        g_vol += (vol - g_vol) * .001f; g_mus += (mus - g_mus) * .001f;
        float sum[2] = {};
        if (g_stand > .001f) for (Voice& v : g_voice) {
            if (!v.clip) continue;
            const Clip& c = *v.clip;
            if (v.gain != v.want) v.gain = v.gain < v.want ? (std::min)(v.want, v.gain + v.slope) : (std::max)(v.want, v.gain - v.slope);
            if (v.leaving && v.gain <= 0) { v.clip = nullptr; continue; }
            const uint32_t k = uint32_t(v.at), k1 = k + 1 < c.frames ? k + 1 : v.loop ? 0 : k;
            const float f = float(v.at - k);
            float l = float(c.pcm[k * 2]) * (1 - f) + float(c.pcm[k1 * 2]) * f, r = float(c.pcm[k * 2 + 1]) * (1 - f) + float(c.pcm[k1 * 2 + 1]) * f;
            if (v.width < 1) { const float m = .5f * (l + r), s = .5f * (l - r) * v.width; l = m + s; r = m - s; }
            if (v.dull < .99f) { const float q = v.dull * v.dull; v.low[0] += (l - v.low[0]) * q; v.low[1] += (r - v.low[1]) * q; l = v.low[0]; r = v.low[1]; }
            // All of it steps back by six decibels for a voice, as in the mixdown a film is judged by (laras_home/films/mix.py).
            const float g = v.gain * (v.music ? g_mus : g_vol) * (1 - .5f * g_aside);
            sum[0] += l * v.left * g; sum[1] += r * v.right * g;
            v.at += c.rate * (g_stand > .5f ? 1. : 0.);
            if (v.at >= c.frames) { if (v.loop) v.at -= c.frames; else v.clip = nullptr; }
        }
        for (int e = 0; e < 2; ++e) {
            float x = sum[e] * g_level * g_stand / 32768;
            const float a = std::fabs(x);
            if (a > .7f) x = (x < 0 ? -1.f : 1.f) * (.7f + .3f * std::tanh((a - .7f) / .3f));
            const float y = float(out[i * 2 + e]) * (1 - g_share) + x * 32767;
            out[i * 2 + e] = int16_t((std::max)(-32768.f, (std::min)(32767.f, y)));
        }
    }
    for (const Voice& v : g_voice) sounding += v.clip != nullptr;
    g_sounding.store(sounding, std::memory_order_relaxed);
    if (fall > 0 && g_share <= 0) {
        for (Voice& v : g_voice) v = Voice();
        g_sounding.store(0, std::memory_order_relaxed);
        g_on.store(false, std::memory_order_release);
        if (!g_fall.compare_exchange_strong(fall, 0)) g_on.store(true, std::memory_order_release);       // the next film has begun in this moment
    }
}
} }  // namespace trmod::filmsound
