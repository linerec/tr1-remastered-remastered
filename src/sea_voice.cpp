#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include "sea_voice.h"
#include "common.h"
#include "sea_show.h"
#include "whale.h"
#include "vorbis.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <memory>
#include <thread>
#include <vector>

namespace trmod { namespace seavoice {
namespace {
constexpr int kRate = 44100;
struct Clip { std::vector<int16_t> pcm; int frames = 0; };
constexpr const wchar_t* name[Whichs] = {L"visit", L"coin", L"knock", L"answer", L"call", L"whale"};
std::array<std::atomic<Clip*>, Whichs> g_clip{};
std::atomic<bool> g_near{false}, g_busy{false}, g_missing{false};
std::atomic<bool> g_asked{false};
struct Order { int which = 0; float gain = 1, pan = 0; };
std::array<Order, 16> g_orders;
std::atomic<unsigned> g_in{0}, g_out{0};
std::atomic<float> g_right{0}, g_ahead{1};

Clip* read(const std::wstring& path) {
    const HANDLE f = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
    if (f == INVALID_HANDLE_VALUE) return nullptr;
    LARGE_INTEGER size{};
    std::vector<uint8_t> raw;
    DWORD got = 0;
    const bool good = GetFileSizeEx(f, &size) && size.QuadPart > 64 && size.QuadPart < (32 << 20) &&
        (raw.resize(size_t(size.QuadPart)), ReadFile(f, raw.data(), DWORD(raw.size()), &got, nullptr)) && got == raw.size();
    CloseHandle(f);
    if (!good) return nullptr;
    int code = 0;
    const std::unique_ptr<stb_vorbis, void (*)(stb_vorbis*)> v(stb_vorbis_open_memory(raw.data(), int(raw.size()), &code, nullptr), [](stb_vorbis* p) { if (p) stb_vorbis_close(p); });
    if (!v || stb_vorbis_get_info(v.get()).sample_rate != unsigned(kRate)) return nullptr;
    const unsigned frames = stb_vorbis_stream_length_in_samples(v.get());
    if (!frames || frames > unsigned(kRate) * 180) return nullptr;
    auto c = std::make_unique<Clip>();
    c->pcm.resize(size_t(frames) * 2);
    unsigned at = 0;
    while (at < frames) {
        const int k = stb_vorbis_get_samples_short_interleaved(v.get(), 2, c->pcm.data() + size_t(at) * 2, int((frames - at) * 2));
        if (k <= 0) break;
        at += unsigned(k);
    }
    if (!at) return nullptr;
    c->frames = int(at);
    return c.release();
}

// The first five stay. The sixth belongs to exactly one of the reader, the slot and the player.
void put_away() {
    if (const Clip* c = g_clip[Whale].exchange(nullptr)) { delete c; g_busy = false; }
}
DWORD WINAPI unpack(void*) {
    Clip* c = nullptr;
    try { c = read(std::wstring(module_dir()) + L"\\trr_city\\sea\\" + name[Whale] + L".ogg"); }
    catch (const std::bad_alloc&) {}
    if (!c) {
        log("sea: whale.ogg missing or unreadable");
        g_missing = true;
        g_busy = false;
        return 0;
    }
    g_clip[Whale] = c;
    if (!g_near.load()) put_away();                          // she left during the read
    return 0;
}
DWORD WINAPI discard(void* p) { delete static_cast<Clip*>(p); return 0; }

struct Song {
    Clip* clip = nullptr;
    int at = 0, old = 0, last = -1, still = 0, cross = 0, left = 0;
    float gain = 0, step = 0;
    static constexpr int blend = kRate / 20;

    bool follow(double time) {
        const int want = time >= 0 && time < 180 ? int(time * kRate + .5) : -1;
        if (!clip && want >= 0) clip = g_clip[Whale].exchange(nullptr);
        if (!clip) return false;
        const bool moved = want != last;
        if (moved) still = 0;
        last = want;
        if (want < 0 || want >= clip->frames) {
            if (!left) { left = 3 * kRate / 2; step = -gain / float(left); }
        } else if (still >= kRate * 3 / 20) {
            step = -1.f / (.09f * kRate);                  // never restart a held note
        } else {
            left = 0;
            if (gain <= 0) { at = want; cross = 0; }
            else if (moved && std::abs(at - want) > kRate * 3 / 20 && !cross) {
                old = at; at = want; cross = blend;
            }
            step = 1.f / (.08f * kRate);
        }
        return want >= 13 * kRate && want < 45 * kRate && step > 0;
    }
    float sample(int frame, int ear) const {
        return frame < clip->frames ? float(clip->pcm[size_t(frame) * 2 + ear]) : 0.f;
    }
    void add(float& l, float& r, float right, float ahead, float volume) {
        gain = std::clamp(gain + step, 0.f, 1.f);
        if (left && !--left) gain = 0;
        if (gain == 0) return;
        float a = sample(at, 0), b = sample(at, 1);
        ++at;
        if (cross) {
            const float k = float(cross--) / blend;
            a += k * (sample(old, 0) - a); b += k * (sample(old, 1) - b);
            ++old;
        }
        const float mid = .5f * (a + b), side = .5f * (a - b) * ahead, g = .68f * gain * volume;
        l += g * (mid * (1 - .42f * right) + side); r += g * (mid * (1 + .42f * right) - side);
    }
    void release() {
        if (!clip) return;
        if (!QueueUserWorkItem(discard, clip, WT_EXECUTEDEFAULT)) delete clip;
        *this = {};
        g_busy = false;
    }
};
}
void shore(bool nearby) {
    const bool need = nearby && (whale::at() >= 0 || whale::waiting());
    if (g_near.exchange(need) && !need) put_away();
    if (need && !g_missing.load() && !g_busy.exchange(true)) {
        if (!QueueUserWorkItem(unpack, nullptr, WT_EXECUTEDEFAULT)) g_busy = false;
    }
}
void load(const std::wstring& folder) {
    if (g_asked.exchange(true)) return;
    std::thread([folder] {
        int there = 0;
        for (int i = Whale - 1; i >= 0; --i) {
            try {
                if (Clip* c = read(folder + L"\\" + name[i] + L".ogg")) { g_clip[size_t(i)].store(c, std::memory_order_release); ++there; }
            } catch (const std::bad_alloc&) {}
        }
        log("sea: %d of %d sounds are there", there, int(Whale));
    }).detach();
}
void play(Which w, float gain, float pan) {
    if (w < Coin || w >= Whale) return;                      // both shows follow their clocks only
    const unsigned in = g_in.load(std::memory_order_relaxed);
    if (in - g_out.load(std::memory_order_acquire) >= g_orders.size()) return;
    g_orders[in % g_orders.size()] = {int(w), gain, (std::max)(-1.f, (std::min)(1.f, pan))};
    g_in.store(in + 1, std::memory_order_release);
}
void turned(float right, float ahead) { g_right.store(right, std::memory_order_relaxed); g_ahead.store(ahead, std::memory_order_relaxed); }

void render(int16_t* out, int frames) {
    static Song song;
    if (!out) { song.release(); return; }
    struct Voice { const Clip* c = nullptr; int at = 0; float l = 0, r = 0; };
    static std::array<Voice, 6> voice;
    static int at = -1;
    static float loud = 0, back = 1, right = 0, ahead = 1;
    unsigned o = g_out.load(std::memory_order_relaxed);
    const unsigned in = g_in.load(std::memory_order_acquire);
    for (; o != in; ++o) {
        const Order& q = g_orders[o % g_orders.size()];
        const Clip* c = g_clip[size_t(q.which)].load(std::memory_order_acquire);
        if (!c) continue;
        Voice* free_ = &voice[0];
        for (Voice& v : voice) { if (!v.c) { free_ = &v; break; } if (v.at > free_->at) free_ = &v; }
        *free_ = {c, 0, q.gain * (1 - .55f * (std::max)(0.f, q.pan)), q.gain * (1 + .55f * (std::min)(0.f, q.pan))};
    }
    g_out.store(o, std::memory_order_release);
    const float t = seashow::clock();
    const bool frozen = seashow::frozen();
    const Clip* const visit = t >= 0 ? g_clip[Visit].load(std::memory_order_acquire) : nullptr;
    const bool quiet = song.follow(t < 0 && g_near.load() ? whale::at() : -1);
    const float hush = quiet ? 1.f : !frozen ? seashow::air().hush : 0.f, volume = sound_volume(false);
    bool any = loud > 0 || back < 1 || visit || hush > 0 || song.clip;
    for (const Voice& v : voice) any = any || v.c;
    if (!any) { at = -1; return; }
    const int want = int(t * float(kRate));
    if (visit && !frozen && loud <= 0) at = want;
    // Where its clock has gone another way than the sound (a stutter, a test's leap) it fades out and in again at the right place.
    const bool good = visit && !frozen && at >= 0 && std::abs(want - at) < kRate * 3 / 10;
    const float goal = good ? 1.25f : 0.f, step = 1.f / (kRate * .12f), room = 1 - .42f * hush, slow = 1.f / (kRate * 1.2f);
    const float to_r = g_right.load(std::memory_order_relaxed), to_a = g_ahead.load(std::memory_order_relaxed), turn = 1.f / (kRate * .10f);
    static const Clip* last = nullptr;                       // for the fade after it is gone
    if (visit) last = visit;
    for (int i = 0; i < frames; ++i) {
        loud = goal > loud ? (std::min)(goal, loud + step) : (std::max)(goal, loud - step);
        back = room > back ? (std::min)(room, back + slow) : (std::max)(room, back - slow);
        right += (to_r - right) * turn; ahead += (to_a - ahead) * turn;
        float l = float(out[2 * i]) * back, r = float(out[2 * i + 1]) * back;
        if (loud > 0 && last && at >= 0) {
            if (at < last->frames) {
                const float a = last->pcm[size_t(at) * 2], b = last->pcm[size_t(at) * 2 + 1], mid = .5f * (a + b), side = .5f * (a - b) * ahead, g = loud * volume;
                l += g * (mid * (1 - .42f * right) + side); r += g * (mid * (1 + .42f * right) - side);
            }
            ++at;
        }
        if (song.clip) song.add(l, r, right, ahead, volume);
        for (Voice& v : voice) if (v.c) {
            l += v.c->pcm[size_t(v.at) * 2] * v.l * volume; r += v.c->pcm[size_t(v.at) * 2 + 1] * v.r * volume;
            if (++v.at >= v.c->frames) v = {};
        }
        out[2 * i] = int16_t((std::max)(-32768.f, (std::min)(32767.f, l)));
        out[2 * i + 1] = int16_t((std::max)(-32768.f, (std::min)(32767.f, r)));
    }
    song.still = std::min(kRate, song.still + frames);
    if (song.last < 0 && song.gain == 0) song.release();
}
} }
