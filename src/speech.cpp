// See speech.h. Threads: the simulation thread asks, a worker reads and unpacks, the audio thread plays. Between the first two a
// lock that is held for a few instructions; the audio thread takes none: it gets its orders through a ring, and the samples it
// was given stay where they are for ten seconds after the last order that named them.
#define NOMINMAX
#include <windows.h>

#include "speech.h"
#include "voice_level.h" // JOY sound

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <condition_variable>
#include <cstring>
#include <deque>
#include <map>
#include <memory>
#include <mutex>
#include <thread>
#include <vector>

#include "sha256.h"
#include "shortage.h"
#include "voice_lines.h"
#include "vorbis.h"

namespace trmod { namespace speech {
namespace {
using Ticks = uint64_t;
constexpr Ticks kStay = 10000;                            // milliseconds an unpacked line stays after its last use
constexpr size_t kMost = 40;                              // and how many at most
constexpr int kStep = 20;                                 // milliseconds of shape()

// ---- the file: "TRVOICE1", count, rate, bytes of the common head, 0; count times {key, at, bytes, frames, 0}, sorted; the head; the takes.
// Every take is an Ogg Vorbis stream without its first pages: they are the same for all and stand once, as the head.
struct Row { uint64_t key; uint32_t at, bytes, frames, pad; };
static_assert(sizeof(Row) == 24, "voices.py");
struct Book {
    HANDLE file = INVALID_HANDLE_VALUE;
    uint32_t rate = 24000;
    uint64_t data = 0;
    std::vector<Row> rows;
    std::vector<uint8_t> head;
    const Row* row(uint64_t k) const {
        const auto i = std::lower_bound(rows.begin(), rows.end(), k, [](const Row& r, uint64_t q) { return r.key < q; });
        return i != rows.end() && i->key == k ? &*i : nullptr;
    }
    ~Book() { if (file != INVALID_HANDLE_VALUE) CloseHandle(file); }
};
struct Take {                                             // unpacked
    std::vector<int16_t> pcm;
    std::vector<uint8_t> shape;
    Ticks used = 0;
    bool there = false;
};
struct Order { uint64_t key; std::vector<voice::Part> parts; };

std::shared_ptr<const Book> g_book;                       // set by open(), before anybody asks
std::mutex& g_gate = *new std::mutex;
std::condition_variable& g_bell = *new std::condition_variable;
std::map<uint64_t, std::shared_ptr<Take>> g_takes;        // by g_gate
std::deque<Order> g_wanted;                               // by g_gate
std::vector<std::shared_ptr<Take>> g_leaving;             // by g_gate: out of the table, but perhaps still sounding
// Never taken down: when the game quits it still waits for work, and the destructor of a thread that was not joined ends the process as a
// crash (0xC0000409), at every quit. The same for what it waits with.
std::thread& g_worker = *new std::thread;
bool g_end = false;                                       // by g_gate
std::atomic<unsigned> g_missing{0}, g_said{0}, g_broken{0};

bool read_at(const Book& b, uint64_t at, void* to, uint32_t n) {
    OVERLAPPED o = {};
    o.Offset = DWORD(at); o.OffsetHigh = DWORD(at >> 32);
    DWORD got = 0;
    return ReadFile(b.file, to, n, &got, &o) && got == n;
}
bool unpack(const Book& b, const Row& r, std::vector<int16_t>& out) {
    std::vector<uint8_t> ogg(b.head.size() + r.bytes);
    memcpy(ogg.data(), b.head.data(), b.head.size());
    if (!read_at(b, b.data + r.at, ogg.data() + b.head.size(), r.bytes)) return false;
    int code = 0;
    stb_vorbis* v = stb_vorbis_open_memory(ogg.data(), int(ogg.size()), &code, nullptr);
    if (!v) return false;
    const size_t from = out.size();
    out.resize(from + r.frames);
    size_t n = 0;
    if (stb_vorbis_get_info(v).channels == 1)
        while (n < r.frames) {
            const int got = stb_vorbis_get_samples_short_interleaved(v, 1, out.data() + from + n, int(r.frames - n));
            if (got <= 0) break;
            n += size_t(got);
        }
    stb_vorbis_close(v);
    std::fill(out.begin() + ptrdiff_t(from + n), out.end(), int16_t(0));
    voicelevel::fit(out.data()+from,n,int(b.rate)); // JOY sound
    return n * 10 > size_t(r.frames) * 9;
}
void work() {
    for (;;) {
        Order o;
        std::shared_ptr<const Book> book;
        {
            std::unique_lock<std::mutex> hold(g_gate);
            g_bell.wait(hold, [] { return g_end || !g_wanted.empty(); });
            if (g_end) return;
            o = std::move(g_wanted.front());
            g_wanted.pop_front();
            book = g_book;
        }
        const bool all = shortage::spare(shortage::Tick, [&] {
        auto t = std::make_shared<Take>();
        bool ok = book != nullptr;
        for (const auto& p : o.parts) {
            const Row* r = ok ? book->row(p.key) : nullptr;
            ok = r && unpack(*book, *r, t->pcm);
            if (!ok) break;
            t->pcm.resize(t->pcm.size() + size_t(p.gap * book->rate));
        }
        if (!ok) { ++g_broken; t->pcm.assign(1, 0); }
        const size_t step = size_t(book ? book->rate : 24000) * kStep / 1000;
        for (size_t i = 0; i < t->pcm.size(); i += step) {
            double e = 0;
            const size_t n = (std::min)(step, t->pcm.size() - i);
            for (size_t k = 0; k < n; ++k) e += double(t->pcm[i + k]) * t->pcm[i + k];
            t->shape.push_back(uint8_t((std::min)(255., std::sqrt(e / double(n)) / 32768. * 900.)));
        }
        t->there = true;
        const std::lock_guard<std::mutex> hold(g_gate);
        auto& slot = g_takes[o.key];
        t->used = slot ? slot->used : GetTickCount64();
        slot = std::move(t);
        });
        if (all) continue;
        ++g_broken;                                       // no memory for this line: it stays silent, and nobody waits for it
        const std::lock_guard<std::mutex> hold(g_gate);
        if (const auto i = g_takes.find(o.key); i != g_takes.end() && i->second) i->second->there = true;
    }
}
// The take of a key, asked for if it is not there. With g_gate held.
std::shared_ptr<Take> take(uint64_t k, const std::vector<voice::Part>& parts) {
    const Ticks now = GetTickCount64();
    auto& slot = g_takes[k];
    if (!slot) {
        auto one = std::make_shared<Take>();
        one->shape.assign(1, 0);
        one->pcm.assign(1, 0);                            // what is heard of it if there is no memory for more (work())
        g_wanted.push_back({k, parts});
        slot = std::move(one);
        g_bell.notify_one();
        if (g_takes.size() > kMost) {                     // the one longest unasked leaves the table, and lives on for a while
            auto old = g_takes.end();
            for (auto i = g_takes.begin(); i != g_takes.end(); ++i)
                if (i->first != k && i->second && i->second->there && (old == g_takes.end() || i->second->used < old->second->used)) old = i;
            if (old != g_takes.end()) { g_leaving.push_back(old->second); g_takes.erase(old); }
        }
    }
    g_takes[k]->used = now;
    return g_takes[k];
}
void sweep() {                                            // with g_gate held
    const Ticks now = GetTickCount64();
    for (auto i = g_takes.begin(); i != g_takes.end();) if (i->second && i->second->there && now - i->second->used > kStay * 3) { g_leaving.push_back(i->second); i->second->used = now; i = g_takes.erase(i); } else ++i;
    g_leaving.erase(std::remove_if(g_leaving.begin(), g_leaving.end(), [&](const std::shared_ptr<Take>& t) { return now - t->used > kStay; }), g_leaving.end());
}

// ---------------------------------------------------------------------------------------------------- what a story says
struct Say { uint32_t line = 0; const int16_t* pcm = nullptr; uint32_t frames = 0, rate = 24000; int kind = 0, fade = 0; float echo = 0; };   // pcm null: let it go
constexpr int kHorns = 10;   // four horns already in the recording
constexpr int kHall = 9;                                  // the kind of what comes out of a hall's loudspeakers
std::array<Say, 16> g_ring;                               // simulation -> audio
std::atomic<unsigned> g_in{0}, g_out{0};
std::atomic<uint32_t> g_line{0};                          // the audio thread's: which line sounds, how far it is, and when it is over
std::atomic<uint32_t> g_done{0};
std::atomic<int> g_ms{0};
std::atomic<bool> g_behind{false}; // JOY sound
std::atomic<float> g_left{1}, g_right{1}, g_loud{1};
std::atomic<uint32_t> g_hall_done{0};                     // the same for the loudspeakers: they do not end anybody's line
std::atomic<float> g_hall_near{0};
std::atomic<bool> g_held{false}, g_hush{false};
std::atomic<uint64_t> g_beat{0};                          // when the game last took a step: while it stands still nobody speaks

struct Now {                                              // the simulation thread's own view
    uint32_t line = 0;
    uint64_t key = 0;
    int kind = 0;
    bool sent = false, placed = false;
    float at[3] = {}, echo = 0;
    std::shared_ptr<Take> take;
};
Now &now_ = *new Now, &hall_ = *new Now;                  // who speaks; and what the loudspeaker says. Never taken down: a room may still say hush while the game quits
uint32_t g_serial = 0;
float g_aside = 0;

void send(const Say& s) {
    const unsigned i = g_in.load(std::memory_order_relaxed);
    if (i - g_out.load(std::memory_order_acquire) >= g_ring.size()) return;
    g_ring[i % g_ring.size()] = s;
    g_in.store(i + 1, std::memory_order_release);
}
struct Low { float y = 0; float operator()(float x, float k) { return y += (x - y) * k; } };
struct Mouth {                                            // the audio thread's: one that speaks, one that fades away
    Say s;
    double at = 0;
    float gain = 0, want = 0, slope = 1;
    Low a[2], b[2], wall;
    float behind = 0; // JOY sound
    float left = 1, right = 1;
};
Mouth g_mouth[2];
// A hall of stone and glass: four echoes that come round again and again and lose their brightness, thickened twice; each ear has its own.
template<int N> struct Line { float v[N] = {}; int i = 0; float get() const { return v[i]; } void put(float x) { v[i] = x; if (++i == N) i = 0; } };
template<int N> struct Round {
    Line<N> d; float dull = 0;
    float operator()(float x, float slow) { const float y = d.get(); dull += (y - dull) * .42f; d.put(x + dull * (1.f - float(N) * slow)); return y; }
};
template<int N> struct Thick { Line<N> d; float operator()(float x) { const float y = d.get(), w = x + y * .6f; d.put(w); return y - w * .6f; } };
template<int K> struct Ear {
    Round<2683 + K> a; Round<3167 + K> b; Round<3511 + K> c; Round<3847 + K> d; Thick<563 + K> e; Thick<191 + K> f;
    float operator()(float x, float slow) { return f(e((a(x, slow) + b(x, slow) + c(x, slow) + d(x, slow)) * .25f)); }
};
struct Hall {
    Mouth m;
    bool horns = false;
    Low lo[2], hi[2];
    Line<2205> second;                                    // the other horn, fifty milliseconds farther down the hall
    Ear<0> left; Ear<37> right;
    float echo = 0;                                       // of the last thing said: how big the room is
    int tail = 0;                                         // frames the echo still has
};
Hall& g_hall = *new Hall;
constexpr int kTail = 44100 * 5 / 2;
inline float cubic(const int16_t* p, uint32_t n, double at) {
    const auto i = int64_t(at);
    const float t = float(at - double(i));
    const auto q = [&](int64_t k) { return k < 0 || k >= int64_t(n) ? 0.f : float(p[k]); };
    const float a = q(i - 1), b = q(i), c = q(i + 1), d = q(i + 2);
    return b + .5f * t * (c - a + t * (2 * a - 5 * b + 4 * c - d + t * (3 * (b - c) + d - a)));
}
std::vector<voice::Part> single(uint64_t k) { return {{k, 0}}; }
}

uint64_t key(const char* who, const char* words) {
    std::string s = std::string(who) + "|" + words;
    uint8_t h[32];
    Sha256 sum;
    sum.update(s.data(), s.size());
    sum.finish(h);
    uint64_t k = 0;
    for (int i = 0; i < 8; ++i) k = k << 8 | h[i];
    return k;
}
void open(const wchar_t* path, void (*report)(const char*, ...)) {
    close();
    auto b = std::make_shared<Book>();
    b->file = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, FILE_FLAG_RANDOM_ACCESS, nullptr);
    if (b->file == INVALID_HANDLE_VALUE) return;
    struct { char tag[8]; uint32_t count, rate, head, zero; } h{};
    LARGE_INTEGER size = {};
    constexpr unsigned maxRows = 200000, maxHead = 65536; // JOY net
    const auto refused = [&] {
        if (report) report("speech: %ls refused (%lld bytes, %u takes, limit %u, header %u bytes, limit %u)",
                           path, size.QuadPart, h.count, maxRows, h.head, maxHead);
    };
    if (!GetFileSizeEx(b->file, &size) || !read_at(*b, 0, &h, sizeof h) || memcmp(h.tag, "TRVOICE1", 8) || h.count > maxRows || h.head > maxHead || h.rate < 8000 || h.rate > 48000) return refused();
    b->rate = h.rate;
    b->rows.resize(h.count);
    b->head.resize(h.head);
    b->data = sizeof h + uint64_t(h.count) * sizeof(Row) + h.head;
    if ((h.count && !read_at(*b, sizeof h, b->rows.data(), h.count * uint32_t(sizeof(Row)))) || !read_at(*b, sizeof h + uint64_t(h.count) * sizeof(Row), b->head.data(), h.head)) return refused();
    for (size_t i = 0; i < b->rows.size(); ++i)
        if ((i && b->rows[i].key <= b->rows[i - 1].key) || b->data + b->rows[i].at + b->rows[i].bytes > uint64_t(size.QuadPart) || b->rows[i].frames > h.rate * 120u) return refused();
    g_book = b;
    g_end = false;
    if (!shortage::spare(shortage::Sounds, [] { g_worker = std::thread(work); })) {      // no thread to be had: the town is without voices
        const std::lock_guard<std::mutex> hold(g_gate);
        g_book.reset();
        return;
    }
    voice::length_hook() = [](float hz, float size_, const std::wstring& text) {
        const auto book = g_book;
        double s = 0;
        if (book) for (const auto& p : voice::plan(hz, size_, text, [&](uint64_t k) { return book->row(k) != nullptr; })) s += double(book->row(p.key)->frames) / book->rate + p.gap;
        return s;
    };
}
void close() {
    voice::length_hook() = nullptr;
    { const std::lock_guard<std::mutex> hold(g_gate); g_end = true; g_wanted.clear(); }
    g_bell.notify_all();
    if (g_worker.joinable()) g_worker.join();
    const std::lock_guard<std::mutex> hold(g_gate);
    g_book.reset();
}

// ---- the story's
int length_ms(uint64_t k) { const Row* r = g_book ? g_book->row(k) : nullptr; return r ? int(uint64_t(r->frames) * 1000 / g_book->rate) : 0; }
void ready(uint64_t k) {
    if (!length_ms(k)) return;
    const std::lock_guard<std::mutex> hold(g_gate);
    take(k, single(k));
}
uint32_t say(uint64_t k, const float* at, int kind) {
    if (now_.line) stop(now_.line, 60);
    if (!length_ms(k)) { ++g_missing; return 0; }
    now_ = Now();
    now_.line = ++g_serial; now_.key = k; now_.kind = kind;
    ++g_said;
    move(now_.line, at);
    { const std::lock_guard<std::mutex> hold(g_gate); now_.take = take(k, single(k)); }
    tick(g_held.load(), g_loud.load());
    return now_.line;
}
void move(uint32_t line, const float* at) {
    if (!line || line != now_.line) return;
    now_.placed = at != nullptr;
    if (at) memcpy(now_.at, at, sizeof now_.at);
}
int announce(uint64_t k, const float* at, float echo, bool horns) {
    const int ms = length_ms(k);
    if (!ms || !at) { ++g_missing; return 0; }
    if (hall_.line) hush_hall(60);
    hall_ = Now();
    hall_.line = ++g_serial; hall_.key = k; hall_.kind = horns ? kHorns : kHall; hall_.placed = true; hall_.echo = (std::max)(0.f, (std::min)(1.f, echo));
    memcpy(hall_.at, at, sizeof hall_.at);
    ++g_said;
    { const std::lock_guard<std::mutex> hold(g_gate); hall_.take = take(k, single(k)); }
    return ms;
}
void hush_hall(int fade) {
    if (!hall_.line) return;
    Say s; s.line = hall_.line; s.fade = fade; s.kind = kHall;
    send(s);
    hall_ = Now();
}
void stop(uint32_t line, int fade) {
    if (!line || line != now_.line) return;
    Say s; s.line = line; s.fade = fade;
    send(s);
    now_ = Now();
}
int heard_ms(uint32_t line) {
    if (!line || line != now_.line) return -1;
    if (g_done.load(std::memory_order_acquire) >= line) return -1;
    return g_line.load(std::memory_order_acquire) == line ? g_ms.load(std::memory_order_relaxed) : 0;
}
const uint8_t* shape(uint64_t k, int* steps) {
    const std::lock_guard<std::mutex> hold(g_gate);
    const auto i = g_takes.find(k);
    if (i == g_takes.end() || !i->second || !i->second->there) { if (steps) *steps = 0; return nullptr; }
    i->second->used = GetTickCount64();
    if (steps) *steps = int(i->second->shape.size());
    return i->second->shape.data();
}
float speaking() { return g_aside; }
void quiet() { now_ = hall_ = Now(); g_aside = 0; g_hush = true; }
std::string story() {
    char t[200];
    const std::lock_guard<std::mutex> hold(g_gate);
    snprintf(t, sizeof t, "speech: %zu recordings, %zu unpacked, %u said, %u without a recording, %u broken, line %u at %d ms", g_book ? g_book->rows.size() : 0, g_takes.size(), g_said.load(), g_missing.load(), g_broken.load(), now_.line, heard_ms(now_.line));
    return t;
}
// Who hears it: set by the owner of the camera (sound.cpp), level units.
static float g_ear[3] = {}, g_face[2] = {0, 1};
void tick(bool paused, float volume) {
    g_held = paused;
    g_loud = volume;
    g_beat = GetTickCount64();
    if (now_.line && !now_.sent) {
        std::shared_ptr<Take> t;
        { const std::lock_guard<std::mutex> hold(g_gate); t = take(now_.key, single(now_.key)); }
        if (t->there) {
            now_.take = t; now_.sent = true;
            Say s; s.line = now_.line; s.pcm = t->pcm.data(); s.frames = uint32_t(t->pcm.size()); s.rate = g_book->rate; s.kind = now_.kind;
            send(s);
        }
    }
    if (hall_.line && !hall_.sent) {
        std::shared_ptr<Take> t;
        { const std::lock_guard<std::mutex> hold(g_gate); t = take(hall_.key, single(hall_.key)); }
        if (t->there) {
            hall_.take = t; hall_.sent = true;
            Say s; s.line = hall_.line; s.pcm = t->pcm.data(); s.frames = uint32_t(t->pcm.size()); s.rate = g_book->rate; s.kind = hall_.kind; s.echo = hall_.echo;
            send(s);
        }
    }
    if (hall_.take) hall_.take->used = GetTickCount64();
    if (hall_.line) {                                     // under one roof it is as loud everywhere, and outside it is soon gone
        const float x = hall_.at[0] - g_ear[0], y = hall_.at[1] - g_ear[1], z = hall_.at[2] - g_ear[2], d = std::sqrt(x * x + y * y + z * z) / 1024.f;
        g_hall_near = (std::max)(0.f, (std::min)(1.f, 1.f - (d - 6.35f) / 3.81f));
    }
    if (hall_.line && g_hall_done.load(std::memory_order_acquire) >= hall_.line) hall_ = Now();
    if (now_.take) now_.take->used = GetTickCount64();
    if (now_.line && g_done.load(std::memory_order_acquire) >= now_.line) now_ = Now();
    float l = 1, r = 1;
    if (now_.placed) {
        const float x = now_.at[0] - g_ear[0], y = now_.at[1] - g_ear[1], z = now_.at[2] - g_ear[2], d = std::sqrt(x * x + y * y + z * z) / 1024.f;
        const float far_ = d < 3.f ? 1.f : 3.f / d * (std::max)(0.f, 1.f - (d - 3.f) / 30.f), side = d > .1f ? (x * g_face[1] - z * g_face[0]) / (d * 1024.f) : 0.f;
        l = far_ * (1 - .45f * (std::max)(0.f, side)); r = far_ * (1 + .45f * (std::min)(0.f, side));
    }
    g_behind = now_.placed && blocked && blocked(g_ear,now_.at); // JOY sound
    g_left = l; g_right = r;
    float want = !now_.line || paused ? 0.f : now_.kind == Herself ? .45f : 1.f;             // sound::speaking: 1 is nine decibels
    if (hall_.sent && !paused) want = (std::max)(want, .45f * g_hall_near.load());
    g_aside += (want - g_aside) * (want > g_aside ? .55f : .055f);                            // 30 steps a second: 150 ms down, 600 up
    if (std::fabs(want - g_aside) < .01f) g_aside = want;
    const std::lock_guard<std::mutex> hold(g_gate);
    sweep();
}
void ears(const float* at, float fx, float fz) { memcpy(g_ear, at, sizeof g_ear); const float l = std::hypot(fx, fz) + 1e-4f; g_face[0] = fx / l; g_face[1] = fz / l; }

// ---- the machines'
State find(float hz, float size, const std::wstring& words, Clip& out) {
    out = Clip();
    const auto book = g_book;
    if (!book) return None;
    const uint64_t k = voice::key(hz, size, words) ^ 0x5bd1e995u;                             // a line put together is not one of the file's
    {
        const std::lock_guard<std::mutex> hold(g_gate);
        const auto i = g_takes.find(k);
        if (i != g_takes.end() && i->second && i->second->there) {
            i->second->used = GetTickCount64();
            out.pcm = i->second->pcm.data(); out.frames = uint32_t(i->second->pcm.size()); out.rate = book->rate;
            return There;
        }
        if (i != g_takes.end() && i->second) return Coming;
    }
    const auto parts = voice::plan(hz, size, words, [&](uint64_t q) { return book->row(q) != nullptr; });
    if (parts.empty()) return None;
    const std::lock_guard<std::mutex> hold(g_gate);
    take(k, parts);
    return Coming;
}
void expect(float hz, float size, const std::wstring& words) { Clip c; find(hz, size, words, c); }

// ---------------------------------------------------------------------------------------------------- the audio thread
namespace {
void put(int16_t& o, float y) {
    float v = float(o) + y;
    const float top = 29000;
    if (v > top) v = top + (v - top) / (1 + (v - top) / 3700.f); else if (v < -top) v = -top + (v + top) / (1 - (v + top) / 3700.f);
    o = int16_t((std::max)(-32767.f, (std::min)(32767.f, v)));
}
void hall(int16_t* out, int frames, float loud) {
    Hall& h = g_hall;
    Mouth& m = h.m;
    if (!m.s.pcm && h.tail <= 0) return;
    const float near_ = g_hall_near.load();
    const double step = double(m.s.rate) / 44100.;
    const float slow = 9.1e-5f + (1 - h.echo) * 1.7e-4f, wet = .7f * h.echo;                 // sixty decibels down after a second and a half; in a small room after a third of that
    for (int f = 0; f < frames; ++f) {
        float x = 0;
        if (m.s.pcm) {
            m.gain += (std::max)(-m.slope, (std::min)(m.slope, m.want - m.gain));
            x = cubic(m.s.pcm, m.s.frames, m.at) / 32768.f * m.gain;
            m.at += step;
            if (m.at >= m.s.frames || (m.want == 0 && m.gain <= 0)) { if (g_hall_done.load() < m.s.line) g_hall_done.store(m.s.line, std::memory_order_release); m = Mouth(); h.tail = kTail; }
        } else if (h.tail > 0) --h.tail;
        if (h.horns) {
            const float k = near_ * loud * 32767.f;
            put(out[2*f], (x + wet*h.left(x,slow))*k);
            put(out[2*f+1], (x + wet*h.right(x,slow))*k);
            continue;
        }
        x = h.lo[1](h.lo[0](x, .40f), .44f);              // a horn: 350 to 3500 Hz, pressed a little
        x -= h.hi[0](x, .046f); x -= h.hi[1](x, .034f);
        x = (std::max)(-.55f, (std::min)(.55f, x * 1.7f));
        const float far_ = h.second.get();
        h.second.put(x);
        const float in = x + .7f * far_, dry = x * .66f + far_ * .32f * h.echo, end = m.s.pcm ? 1.f : (std::min)(1.f, float(h.tail) / 8820.f), k = near_ * loud * 32767.f;
        put(out[2 * f], (dry + wet * h.left(in, slow) * end) * k); put(out[2 * f + 1], (dry + wet * h.right(in, slow) * end) * k);
    }
    if (!m.s.pcm && h.tail <= 0) h = Hall();
}
}
void render(int16_t* out, int frames) {
    if (g_hush.exchange(false)) {
        for (Mouth& m : g_mouth) m = Mouth();
        g_hall.m = Mouth(); if (g_hall.tail > 0) g_hall.tail = 0; g_hall = Hall();
        g_hall_done.store((std::max)(g_hall_done.load(), g_line.load()), std::memory_order_release);
        g_out.store(g_in.load(std::memory_order_acquire), std::memory_order_release);
        g_done.store((std::max)(g_done.load(), g_line.load()), std::memory_order_release);
    }
    unsigned r = g_out.load(std::memory_order_relaxed);
    for (const unsigned w = g_in.load(std::memory_order_acquire); r != w; ++r) {
        const Say s = g_ring[r % g_ring.size()];
        if (s.kind == kHall || s.kind == kHorns) {
            Mouth& m = g_hall.m;
            if (s.pcm) { m = Mouth(); m.s = s; m.want = 1; m.slope = 1.f / 90; g_hall.echo = s.echo; g_hall.horns = s.kind == kHorns; }
            else if (m.s.pcm && m.s.line == s.line) { m.want = 0; m.slope = 1.f / (float((std::max)(5, s.fade)) * 44.1f); }
            continue;
        }
        if (!s.pcm) { for (Mouth& m : g_mouth) if (m.s.pcm && m.s.line == s.line) { m.want = 0; m.slope = 1.f / (float((std::max)(5, s.fade)) * 44.1f); } if (g_done.load() < s.line) g_done.store(s.line, std::memory_order_release); continue; }
        if (g_mouth[0].s.pcm) { g_mouth[1] = g_mouth[0]; if (g_mouth[1].want > 0) { g_mouth[1].want = 0; g_mouth[1].slope = 1.f / (60 * 44.1f); } }
        g_mouth[0] = Mouth();
        g_mouth[0].s = s; g_mouth[0].want = 1; g_mouth[0].slope = 1.f / 90;                    // two milliseconds: a take begins with silence
        g_mouth[0].left = g_left.load(); g_mouth[0].right = g_right.load();
        g_ms = 0;
        g_line.store(s.line, std::memory_order_release);
    }
    g_out.store(r, std::memory_order_release);
    if (g_held.load() || GetTickCount64() - g_beat.load() > 250) return;
    const float loud = g_loud.load();
    hall(out, frames, loud);
    for (int i = 0; i < 2; ++i) {
        Mouth& m = g_mouth[i];
        if (!m.s.pcm) continue;
        const double step = double(m.s.rate) / 44100.;
        const float cover = i ? m.behind : float(g_behind.load()); // JOY sound
        const float wl = i ? m.left : g_left.load(), wr = i ? m.right : g_right.load();
        for (int f = 0; f < frames; ++f) {
            m.gain += (std::max)(-m.slope, (std::min)(m.slope, m.want - m.gain));
            float x = cubic(m.s.pcm, m.s.frames, m.at) / 32768.f;
            m.at += step;
            if (m.s.kind == Telephone) {
                x = m.b[1](m.b[0](x, .38f), .42f);
                x -= m.a[0](x, .042f); x -= m.a[1](x, .034f);
                x = (std::max)(-.5f, (std::min)(.5f, x * 1.5f));
            } else if (m.s.kind == Herself) x = m.b[0](x, .55f) * .72f;
            m.behind += (cover-m.behind)*.001f; // JOY sound
            x += m.behind*(.58f*m.wall(x,.16f)-x);
            m.left += (wl - m.left) * .0009f; m.right += (wr - m.right) * .0009f;
            x *= m.gain * loud * 32767.f;
            put(out[2 * f], x * m.left); put(out[2 * f + 1], x * m.right);
        }
        if (!i) g_ms.store(int(m.at * 1000. / m.s.rate), std::memory_order_relaxed);
        if (m.at >= m.s.frames || (m.want == 0 && m.gain <= 0)) {
            if (g_done.load() < m.s.line) g_done.store(m.s.line, std::memory_order_release);
            m = Mouth();
        }
    }
}
} }  // namespace trmod::speech
