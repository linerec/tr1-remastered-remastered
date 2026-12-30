// See city_mix.h. Samples are floats in 16-bit units all the way to the limiter.
#include "city_mix.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstring>
#include <xmmintrin.h>

namespace trmod { namespace citymix {
namespace {
constexpr float kPi = 3.14159265f, kFull = 32768.f;
constexpr float kHead = .0875f / 343.f;                 // seconds across half a head
constexpr float kTop = 23000.f;                         // the limiter's ceiling: the game's own sounds need room beside us
constexpr int kFade = kRate * 9 / 10;                   // of two pieces of a bed

template <class T> T clamp(T v, T lo, T hi) { return (std::min)(hi, (std::max)(lo, v)); }
bool sane(const Play& p) {
    const float all = p.gain + p.side + p.ahead + p.cut + p.pitch + p.send + p.wait;
    return std::isfinite(all) && p.gain >= 0 && p.gain < 200 && p.cut > 0 && p.pitch > .01f && p.pitch < 16 && p.wait < 60 && p.send >= 0 && p.send < 200;
}
float one_pole(float hz) { return 1.f - std::exp(-2.f * kPi * (std::min)(hz, 20000.f) / kRate); }

struct Raw { char name[24]; uint32_t first, count; float level, near_, reach, bend; uint32_t flags, pad; };
struct RawClip { uint32_t rate, frames, coding, bytes; uint64_t at; float gain; uint32_t cycles; };
static_assert(sizeof(Raw) == 56 && sizeof(RawClip) == 32, "sound_kit.py");

inline int16_t decode(const uint8_t* p,size_t i,int& v,int& k) {         // sound_kit.py's ima()
    static const int step[89] = {7, 8, 9, 10, 11, 12, 13, 14, 16, 17, 19, 21, 23, 25, 28, 31, 34, 37, 41, 45, 50, 55, 60, 66, 73, 80, 88, 97, 107, 118,
        130, 143, 157, 173, 190, 209, 230, 253, 279, 307, 337, 371, 408, 449, 494, 544, 598, 658, 724, 796, 876, 963, 1060, 1166, 1282, 1411, 1552,
        1707, 1878, 2066, 2272, 2499, 2749, 3024, 3327, 3660, 4026, 4428, 4871, 5358, 5894, 6484, 7132, 7845, 8630, 9493, 10442, 11487, 12635, 13899,
        15289, 16818, 18500, 20350, 22385, 24623, 27086, 29794, 32767};
    static const int turn[8] = {-1, -1, -1, -1, 2, 4, 6, 8};
    const int c = (p[i >> 1] >> (4 * (i & 1))) & 15, s = step[k];
    const int e = (s >> 3) + (c & 4 ? s : 0) + (c & 2 ? s >> 1 : 0) + (c & 1 ? s >> 2 : 0);
    v = clamp(c & 8 ? v - e : v + e, -32768, 32767);
    k = clamp(k + turn[c & 7], 0, 88);
    return int16_t(v);
}
void unpack(const uint8_t* p,size_t n,int16_t* out) {
    int v=0,k=0;
    for(size_t i=0;i<n;++i) out[i]=decode(p,i,v,k);
}
}

// ---------------------------------------------------------------------------------------------- the bank
bool Bank::load(const uint8_t* d, size_t bytes, std::string& why) {
    street_.clear();streetBegin_=size_t(-1);
    gunStart_=gunEnd_=0; // BANG
    groups_.clear(); clips_.clear(); pcm_.clear(); steps_.clear();
    uint32_t h[6];
    if (bytes < 32 || memcmp(d, "TRCSND01", 8)) { why = "not a bank of sounds"; return false; }
    memcpy(h, d + 8, sizeof h);
    const size_t ng = h[0], nc = h[1];
    if (ng > 4096 || nc > 65535 || 32 + ng * sizeof(Raw) + nc * sizeof(RawClip) > bytes) { why = "bad head"; return false; }
    std::vector<Raw> g(ng);
    std::vector<RawClip> c(nc);
    memcpy(g.data(), d + 32, ng * sizeof(Raw));
    memcpy(c.data(), d + 32 + ng * sizeof(Raw), nc * sizeof(RawClip));
    size_t total = 0;
    for (const RawClip& q : c) {
        const size_t need = q.coding ? (size_t(q.frames) + 1) / 2 : size_t(q.frames) * 2;
        if (q.rate < 8000 || q.rate > 48000 || q.frames < 16 || q.coding > 1 || q.bytes != need || q.at > bytes || need > bytes - q.at ||
            !std::isfinite(q.gain)) { why = "bad clip"; return false; }
        total += q.frames + 5;
        if (total > (128u << 20)) { why = "too long"; return false; }
    }
    pcm_.assign(total, 0);
    size_t at = 2;
    for (const RawClip& q : c) {
        if (q.coding) unpack(d + q.at, q.frames, &pcm_[at]);
        else memcpy(&pcm_[at], d + q.at, q.bytes);
        clips_.push_back({q.rate, q.frames, at, q.gain, q.cycles < q.frames / 16 ? q.cycles : 0});
        at += q.frames + 5;
    }
    for (const Raw& q : g) {
        if (q.first > nc || q.count > nc - q.first || !q.count || q.name[23]) { why = "bad group"; groups_.clear(); return false; }
        Group o;
        memcpy(o.name, q.name, sizeof o.name);
        o.first = q.first; o.count = q.count; o.level = q.level; o.near_ = (std::max)(.5f, q.near_); o.reach = (std::max)(o.near_ * 1.5f, q.reach);
        o.bend = q.bend; o.flags = q.flags; o.pad = 0;
        groups_.push_back(o);
        // BANG. The crowd and the individual cries get half the street trim.
        if (!strncmp(o.name,"cry_",4) || !strncmp(o.name,"crowd_panic",11) ||
            !strcmp(o.name,"crowd_gasp") || !strcmp(o.name,"crowd_scream") || !strcmp(o.name,"crowd_shaken"))
            for (uint32_t i=o.first;i<o.first+o.count;++i) clips_[i].cry=true;
        for (uint32_t i = q.first; q.flags & Loop && i < q.first + q.count; ++i) {     // what lies past a loop's end is its start
            int16_t* p = &pcm_[clips_[i].at];
            const size_t n = clips_[i].frames;
            p[-2] = p[n - 2]; p[-1] = p[n - 1]; p[n] = p[0]; p[n + 1] = p[1]; p[n + 2] = p[2];
        }
    }
    return true;
}
// Read last. Each take has a name, frame count, IMA stream and 50 Hz mouth curve.
bool Bank::street(std::vector<uint8_t>& data) {
    if(!street_.empty() || data.size()<16 || data.size()>(192u<<20) || memcmp(data.data(),"TRRHUM02",8)) return false;
    uint32_t h[2];
    memcpy(h,data.data()+8,8);
    if(!h[0] || h[0]+clips_.size()>65535 || h[1]!=24000) return false;
    std::vector<Clip> add;
    add.reserve(h[0]);
    size_t at=16;
    for(unsigned i=0;i<h[0];++i) {
        if(at+80>data.size() || !data[at] || data[at+63]) return false;
        uint32_t n;
        uint32_t number;
        float pause;
        memcpy(&number,data.data()+at+64,4);
        memcpy(&n,data.data()+at+72,4);
        memcpy(&pause,data.data()+at+76,4);
        if(number>=32 || !(pause>=-1 && pause<=60)) return false;
        if(n<16 || n>24000*360) return false;
        at+=80;
        add.push_back({h[1],n,at,1,0,false,true});
        at+=(n+1)/2+(n+479)/480;
    }
    if(at!=data.size()) return false;
    clips_.reserve(clips_.size()+add.size());
    streetBegin_=clips_.size();
    clips_.insert(clips_.end(),add.begin(),add.end());
    street_.swap(data);
    return true;
}
// GUNS: append the separately packed takes before publication. Keep city PCM in place.
bool Bank::append(const uint8_t* d,size_t bytes,std::string& why,bool movement) { // JOY sound
    if (movement) { // JOY sound
        why="bad joy pack";
        if (!d || bytes<32 || bytes>=24000000 || groups_.empty()) return false;
        uint32_t h[2];
        memcpy(h,d+8,sizeof h);
        if (h[0]!=55 || !h[1] || h[1]>512 || bytes<32+55*sizeof(Raw)+h[1]*sizeof(RawClip)) return false;
        size_t total=0;
        for (unsigned i=0;i<h[1];++i) {
            RawClip q;
            memcpy(&q,d+32+55*sizeof(Raw)+i*sizeof q,sizeof q);
            total+=q.frames;
            if (total>24000000 || q.cycles || q.frames>q.rate*20ull) return false;
        }
    }
    Bank b;
    if(!b.load(d,bytes,why)) return false;
    why=movement?"bad joy pack":"bad fight pack"; // JOY sound
    if(movement && b.find("hair_wind")<0) return false; // JOY sound
    if(b.bytes()>(100u<<20) || b.find(movement?"palm_brick":"gun_pistol_blow")<0 || clips_.size()+b.count()>65535 || // JOY sound
       groups_.size()+b.groups_.size()>4096) return false;
    for(const Group& g:b.groups_) if(g.flags>(movement?1u:0u) || find(g.name)>=0 || !(g.level>0 && g.level<=4 && // JOY sound
        g.bend>=0 && g.bend<.3f && g.reach<=500 && g.near_<=20)) return false;
    for(const Clip& c:b.clips_) if(!(c.gain>0 && c.gain<=4)) return false;
    clips_.reserve(clips_.size()+b.count());
    groups_.reserve(groups_.size()+b.groups_.size());
    for(auto& c:b.clips_) c.at+=pcm_.size()+steps_.size();
    for(auto& g:b.groups_) g.first+=uint32_t(clips_.size());
    steps_.insert(steps_.end(),b.pcm_.begin(),b.pcm_.end());
    if (!movement) gunStart_=groups_.size(); // JOY sound
    groups_.insert(groups_.end(),b.groups_.begin(),b.groups_.end());
    if (!movement) gunEnd_=groups_.size(); // JOY sound
    clips_.insert(clips_.end(),b.clips_.begin(),b.clips_.end());
    why.clear();
    return true;
}
// Any number of sounds with names nobody has yet; everything or nothing. VENICE
bool Bank::tale(const uint8_t* d, size_t bytes, std::string& why) {
    why = "bad story pack";
    if (!d || bytes < 32 || bytes >= 24000000 || groups_.empty()) return false;
    uint32_t h[2];
    memcpy(h, d + 8, sizeof h);
    if (!h[0] || h[0] > 64 || !h[1] || h[1] > 256 || bytes < 32 + h[0] * sizeof(Raw) + h[1] * sizeof(RawClip)) return false;
    size_t total = 0;
    for (unsigned i = 0; i < h[1]; ++i) {
        RawClip q;
        memcpy(&q, d + 32 + h[0] * sizeof(Raw) + i * sizeof q, sizeof q);
        total += q.frames;
        if (total > 24000000 || q.cycles || !q.rate || q.frames > q.rate * 120ull) return false;
    }
    Bank b;
    if (!b.load(d, bytes, why)) return false;
    why = "bad story pack";
    if (clips_.size() + b.count() > 65535 || groups_.size() + b.groups_.size() > 4096) return false;
    for (size_t i = 0; i < b.groups_.size(); ++i) {
        const Group& g = b.groups_[i];
        if (g.flags > 1 || find(g.name) >= 0 || b.find(g.name) != int(i) ||
            !(g.level > 0 && g.level <= 4 && g.bend >= 0 && g.bend < .3f && g.near_ > 0 && g.near_ <= g.reach && g.reach <= 500)) return false;
    }
    for (const Clip& c : b.clips_) if (!(c.gain > 0 && c.gain <= 4)) return false;
    clips_.reserve(clips_.size() + b.count());
    groups_.reserve(groups_.size() + b.groups_.size());
    for (auto& c : b.clips_) c.at += pcm_.size() + steps_.size();
    for (auto& g : b.groups_) g.first += uint32_t(clips_.size());
    steps_.insert(steps_.end(), b.pcm_.begin(), b.pcm_.end());
    groups_.insert(groups_.end(), b.groups_.begin(), b.groups_.end());
    clips_.insert(clips_.end(), b.clips_.begin(), b.clips_.end());
    why.clear();
    return true;
}
bool Bank::footsteps(const uint8_t* d, size_t bytes, std::string& why, bool rewind) {
    // Same container, but strictly short PCM one-shots. Bound decoded size even
    // for a file whose clip records point to the same range over and over.
    why = "invalid footstep pack";
    if (!d || bytes < 32 || bytes > (8u << 20) || groups_.empty() || (!rewind && !steps_.empty()) || (rewind && find("rw_hunt")>=0)) return false;
    uint32_t h[2];
    memcpy(h, d + 8, sizeof h);
    const size_t ng = h[0], nc = h[1], start = 32 + ng * sizeof(Raw), tail = start + nc * sizeof(RawClip);
    if (!ng || ng > 32 || !nc || nc > 512 || tail > bytes || clips_.size() + nc > 65535) return false;
    size_t total = 0;
    for (size_t i = 0; i < nc; ++i) {
        RawClip q;
        memcpy(&q, d + start + i * sizeof q, sizeof q);
        total += q.frames;
        if (q.at < tail || q.coding || q.cycles || q.frames > uint64_t(q.rate)*(rewind?3:1) || total > (4u << 20) || !(q.gain > 0 && q.gain <= 4)) return false;
    }
    for (size_t i = 0; i < ng; ++i) {
        Raw q;
        memcpy(&q, d + 32 + i * sizeof q, sizeof q);
        if (q.flags || !(q.level > 0 && q.level <= 4 && q.bend >= 0 && q.bend <= .25f &&
                         q.near_ > 0 && q.near_ <= q.reach && q.reach <= 4000)) return false;
    }
    Bank pack;
    if (!pack.load(d, bytes, why)) return false;
    auto next = groups_;
    for (size_t i = 0; i < ng; ++i) {
        Group q = pack.groups_[i];
        const bool door = !strcmp(q.name,"car_door") || !strcmp(q.name,"car_latch") || !strcmp(q.name,"car_cabin") || !strcmp(q.name,"car_outside");
        if (rewind) {
            if (strncmp(q.name,"rw_",3) || !q.name[3] || find(q.name)>=0) return false;
        } else if (!door && ((strncmp(q.name,"step_",5) && strncmp(q.name,"bare_",5)) || !q.name[5])) return false;
        for (size_t j = 0; j < i; ++j) if (!strcmp(q.name, pack.groups_[j].name)) return false;
        q.first += uint32_t(clips_.size());
        auto it = std::find_if(next.begin(), next.end(), [&](const Group& a) { return !strcmp(q.name, a.name); });
        if (it == next.end()) next.push_back(q);
        else *it = q;
    }
    if (next.size() > 4096) return false;
    // Keep the large city PCM allocation intact. Only the metadata changes.
    for (Clip& c : pack.clips_) c.at += pcm_.size()+steps_.size();
    clips_.insert(clips_.end(), pack.clips_.begin(), pack.clips_.end());
    if(steps_.empty()) steps_.swap(pack.pcm_);
    else steps_.insert(steps_.end(),pack.pcm_.begin(),pack.pcm_.end());
    groups_.swap(next);
    why.clear();
    return true;
}
// BANG. The pack has no _r variants. Skip the hundreds of street names.
int Bank::shot(const char* name) const {
    for (size_t i=gunStart_;i<gunEnd_;++i) if (!strcmp(name,groups_[i].name)) return int(i);
    return -1;
}
int Bank::find(const char* name) const {
    int plain = -1;
    const size_t n = strlen(name);
    for (size_t i = 0; i < groups_.size(); ++i) {
        const char* const g = groups_[i].name;
        if (strncmp(g, name, n)) continue;
        if (!g[n]) { if (!real_) return int(i); if (plain < 0) plain = int(i); }
        else if (real_ && !strcmp(g + n, "_r")) return int(i);
    }
    return plain;
}

// ---------------------------------------------------------------------------------------------- voices
Mixer::Mixer() {
    static const int length[kDelays] = {1129, 1327, 1559, 1823, 2131, 2477, 2857, 3323};         // primes, 26 to 75 ms
    for (int i = 0; i < kDelays; ++i) comb_[i].assign(size_t(length[i]), 0.f);
}
bool Mixer::below() const {
    for (const Voice& v : voices_) if (v.on && (v.now.flags & Lower)) return true;
    return false;
}
void Mixer::wipe() {
    for (Voice& v : voices_) v.on = false;
    std::fill(line_.begin(), line_.end(), 0.f);
    for (auto& c : comb_) std::fill(c.begin(), c.end(), 0.f);
    std::fill(std::begin(comb_low_), std::end(comb_low_), 0.f);
    for (Echo& e : echo_) e = Echo();
    send_low_ = wet_ = held_peak_ = 0;
    lim_ = 1;
    water_ = muffled_[0] = muffled_[1] = 0;
    for (int h = 0; h < 2; ++h) low_[h] = body_[h] = howl_[h] = Svf();
    wind_ = Wind();
    memset(held_, 0, sizeof held_);
}
float Mixer::noise() {
    seed_ ^= seed_ << 13; seed_ ^= seed_ >> 17; seed_ ^= seed_ << 5;
    return float(int32_t(seed_)) * (1.f / 2147483648.f);
}
void Mixer::start(const Bank& bank, Voice& v, const Play& p) {
    v = Voice();
    v.source = &bank; v.key = p.key; v.now = p; v.on = v.fresh = true;
    v.wait = int((std::max)(0.f, p.wait) * kRate);
    const Clip& c = bank.clip(p.clip);
    if ((p.flags & Contact) && p.skip<c.frames && !c.street) v.head[0].pos=p.skip; // JOY sound
    if ((p.flags & Loop) && !c.street) {
        const float n = float(c.frames);
        v.head[0].pos = (noise() * .5f + .5f) * (n - 1);
        // Pieces of five to nine seconds; the second head sleeps until the first is nearly through.
        v.head[0].long_ = v.head[0].left = int((7.f + 2.f * noise()) * kRate);
        v.head[1].left = 0;
    }
}
void Mixer::take(const Bank& bank, const Scene& s) {
    stamp_ = s.stamp;
    goal_ = s.master;
    for (Voice& v : voices_) if (v.on) v.dying = true;
    const int n = clamp(s.count, 0, kPlays);
    for (int i = 0; i < n; ++i) {
        const Play& p = s.play[i];
        const Bank* source = p.flags & Lower ? s.deep : &bank;
        if (!source || !p.key || p.clip >= source->count() || !sane(p)) continue;
        Voice* mine = nullptr;
        Voice* spare = nullptr;
        for (Voice& v : voices_) {
            if (v.on && v.key == p.key) { mine = &v; break; }
            if (!v.on) { if (!spare) spare = &v; }
        }
        if (mine) {
            if (mine->source != source || mine->now.clip != p.clip) { mine->key = 0; mine = nullptr; }    // another take of it: the old one dies away
            else { mine->now = p; mine->dying = false; continue; }
        }
        if (!spare) for (Voice& v : voices_) if (v.dying && (!spare || v.env * v.gain < spare->env * spare->gain)) spare = &v;
        if (spare) start(*source, *spare, p);
    }
    for (int i = 0; i < kTaps; ++i) {
        Echo& e = echo_[i];
        const Tap& t = s.room.tap[i];
        const float want = clamp(t.delay, .002f, 1.4f) * kRate;
        if (e.mix >= 1 && std::fabs(want - e.to) > .02f * e.to + 8) { e.from = e.to; e.to = want; e.mix = e.from > 0 ? 0.f : 1.f; }
    }
}

void Mixer::voice(const Bank& bank, Voice& v, float* l, float* r, float* send) {
    const Clip& c = bank.clip(v.now.clip);
    const int16_t* pcm = bank.pcm(c);
    const Play& p = v.now;
    int from = 0;
    if (v.wait > 0) {
        if (v.dying) { v.on = false; return; }
        if (v.wait >= kPiece) { v.wait -= kPiece; return; }
        from = v.wait;
        v.wait = 0;
    }
    const double n = c.frames, step = double(p.pitch) * c.rate / kRate;
    if (v.fresh) v.step = step;
    const double dstep = (step - v.step) / kPiece;
    // One read of the clip; both heads of a bed that is changing over.
    float mono[kPiece];
    std::fill(mono, mono + kPiece, 0.f);
    const auto read = [&](double q) {
        const int i = int(q);
        const float t = float(q - i);
        const float a = pcm[i - 1], b = pcm[i], d = pcm[i + 1], e = pcm[i + 2];
        const float m = .5f * (d - a), o = .5f * (e - b);
        return b + t * (m + t * (3 * (d - b) - 2 * m - o + t * (2 * (b - d) + m + o)));
    };
    // JOY sound. A short take may finish several controls before its order disappears.
    // Keep the key until then. A new key can still sound immediately.
    if (c.street) {
        const uint8_t* bytes=bank.ima(c);
        double q=v.head[0].pos,st=v.step;
        for(int i=from;i<kPiece;++i) {
            if(q>=n) {
                if(!(p.flags & Loop)) break; // keep the key until the director retires it
                q-=n;v.next=v.index=v.predictor=0;
            }
            int j=int(q);
            while(v.next<=j+2) {
                v.last[v.next&3]=v.next<int(c.frames)?float(decode(bytes,v.next,v.predictor,v.index)):0.f;
                ++v.next;
            }
            float a=j?v.last[(j-1)&3]:0,b=v.last[j&3],d=v.last[(j+1)&3],e=v.last[(j+2)&3];
            float m=.5f*(d-a),o=.5f*(e-b),t=float(q-j);
            mono[i]=b+t*(m+t*(3*(d-b)-2*m-o+t*(2*(b-d)+m+o)));
            q+=st;st+=dstep;
        }
        v.head[0].pos=q;
    } else if (!(p.flags & Loop)) {
        double q = v.head[0].pos, st = v.step;
        for (int i = from; i < kPiece; ++i) {
            if (q >= n - 1) break;
            mono[i] = read(q) * float((std::min)(1., (n-1-q) * 500 / c.rate));
            q += st; st += dstep;
        }
        v.head[0].pos = q;
    } else if (p.flags & Tone && c.cycles < 4) {
        double q = v.head[0].pos, st = v.step;
        for (int i = from; i < kPiece; ++i) {
            mono[i] = read(q);
            q += st; st += dstep;
            if (q >= n) q -= n;
        }
        v.head[0].pos = q;
    } else {
        // Two that know nothing of each other cross at equal power, two turns of one engine at equal strength.
        const bool tone = (p.flags & Tone) != 0;
        const auto curve = [&](int k) { const float t = float(k) / kFade; return tone ? t : std::sin(kPi / 2 * t); };
        for (int h = 0; h < 2; ++h) {
            Head& a = v.head[h];
            if (a.left <= 0) continue;
            const double was = a.pos;
            double q = was, st = v.step;
            for (int i = from; i < kPiece && a.left > 0; ++i, --a.left) {
                const int done = a.long_ - a.left;
                float g = 1;
                if (done < kFade) g = curve(done);
                if (a.left < kFade) g *= curve(a.left);
                mono[i] += read(q) * g;
                q += st; st += dstep;
                if (q >= n) q -= n;
            }
            a.pos = q;
            Head& b = v.head[1 - h];
            if (a.left > 0 && a.left <= kFade + kPiece && b.left <= 0) {
                // Somewhere else, and not near to where this one is: nobody hears the same seconds twice running.
                double far_ = .25 + .5 * (noise() * .5 + .5);
                if (tone) far_ = std::floor(far_ * c.cycles) / c.cycles;
                b.pos = std::fmod((h ? q : was) + n * far_, n);          // the second head begins in this very piece
                b.long_ = b.left = int((7.f + 2.f * noise()) * kRate);
            }
        }
    }
    v.step = step;

    // Air and walls, then what each ear gets of it: later and duller on the far side of the head.
    const float k1 = one_pole(p.cut), k0 = v.fresh ? k1 : v.k, dk = (k1 - k0) / kPiece;
    const float g1 = p.gain * c.gain * (c.cry ? cry_ : 1.f), // BANG
                 g0 = v.fresh ? g1 : v.gain, dg = (g1 - g0) / kPiece;
    const float s1 = p.send, s0 = v.fresh ? s1 : v.send, ds = (s1 - s0) / kPiece;
    const float env1 = v.dying ? (std::max)(0.f, v.env - float(kPiece) / (kRate * (c.street || (p.key>>24)==0xce ? .018f : .12f)) /* CRY */) :
                                 (std::min)(1.f, v.env + float(kPiece) / (kRate * (p.flags & Loop ? (p.flags & Contact ? .025f : .25f) : .002f))); // JOY sound
    const float de = (env1 - v.env) / kPiece;
    float work[kPiece];
    float a = v.lp1, b = v.lp2, k = k0, g = g0, e = v.env, se = s0;
    for (int i = 0; i < kPiece; ++i) {
        k += dk; g += dg; e += de; se += ds;
        a += k * (mono[i] - a);
        b += k * (a - b);
        work[i] = b * g * e;
        send[i] += work[i] * se;
    }
    v.lp1 = a; v.lp2 = b;
    float joined[kPiece + 64];
    memcpy(joined, v.ring, sizeof v.ring);
    memcpy(joined + 64, work, sizeof work);
    const float side = clamp(p.side, -1.f, 1.f), lateral = std::asin(side);
    float* const out[2] = {l, r};
    for (int h = 0; h < 2; ++h) {
        Ear& q = v.ear[h];
        const float towards = h ? side : -side;         // 1: the source is straight out of this ear
        const float itd = towards >= 0 ? 0.f : kHead * kRate * (std::fabs(lateral) + std::fabs(side));
        const float alpha = 1.05f + .95f * std::cos((1.f - towards) * .5f * kPi * 1.2f);
        constexpr float w = 1.f / (2.f * kRate * .0875f / (2.f * 343.f));               // Brown and Duda's head
        const float a0 = 1.f / (1.f + w * 1.f), a1 = (w - 1.f) * a0;
        const float n0 = (alpha + w) * a0, n1 = (w - alpha) * a0;
        if (v.fresh) { q.delay = itd; q.b0 = n0; q.b1 = n1; }
        const float dd = (itd - q.delay) / kPiece, d0 = (n0 - q.b0) / kPiece, d1 = (n1 - q.b1) / kPiece;
        float x1 = q.x1, y1 = q.y1, d = q.delay, c0 = q.b0, c1 = q.b1;
        if (dd == 0 && d == 0 && d0 == 0 && d1 == 0) {
            // The nearer ear has no delay. Most pieces are between control changes.
            for (int i = 0; i < kPiece; ++i) {
                const float x = work[i];
                y1 = c0 * x + c1 * x1 - a1 * y1;
                x1 = x;
                out[h][i] += y1;
            }
        } else for (int i = 0; i < kPiece; ++i) {
            d += dd; c0 += d0; c1 += d1;
            const float at = float(64 + i) - d;
            const int j = int(at);
            const float t = at - float(j), x = joined[j] + (j + 1 < kPiece + 64 ? joined[j + 1] - joined[j] : 0.f) * t;
            const float y = c0 * x + c1 * x1 - a1 * y1;
            x1 = x; y1 = y;
            out[h][i] += y;
        }
        q.x1 = x1; q.y1 = y1; q.delay = itd; q.b0 = n0; q.b1 = n1;
    }
    memcpy(v.ring, work + kPiece - 64, sizeof v.ring);
    v.k = k1; v.gain = g1; v.send = s1; v.env = env1; v.fresh = false;
    if (v.dying && (env1 <= 0 || (!(p.flags & Loop) && v.head[0].pos >= n-1))) { v.on = false; v.key = 0; }
}

float Mixer::Svf::band(float x, float g, float k) {
    const float h = 1.f / (1.f + g * (g + k)), v = (x - (g + k) * a - b) * h, m = g * v + a;
    a = g * v + m;
    const float l = g * m + b;
    b = g * m + l;
    return m * k;
}

// ---------------------------------------------------------------------------------------------- the whole
void Mixer::render(int16_t* stereo, size_t frames, const Bank& bank, const Scene& s, bool live) {
    const auto t0 = std::chrono::steady_clock::now();
    static_assert(kPiece == 64, "a voice's ring is one piece");
    // What dies away must not end in numbers so small that the processor takes a hundred times as long over them.
    struct Small { unsigned was = _mm_getcsr(); Small() { _mm_setcsr(was | 0x8040); } ~Small() { _mm_setcsr(was); } } small;
    if (live && s.stamp != stamp_) take(bank, s);
    const auto room_for = [&](size_t from, size_t to) {
        int full = 0;
        for (size_t i = from * 2, e = (std::min)(frames, to) * 2; i < e; ++i) full = (std::max)(full, std::abs(int(stereo[i])));
        return (std::min)(kTop - focus_ * (kTop - 8400.f), (std::max)(7000.f, 32300.f - float(full))); // BANG
    };
    {   // The first samples of this buffer were made ready before anybody knew what the game would put into it.
        const float room = room_for(0, 2 * size_t(kPiece));
        float peak = 0;
        for (int h = 0; h < 2; ++h) for (int i = spent_; i < kPiece; ++i) peak = (std::max)(peak, std::fabs(give_[h][i]));
        if (peak > room) for (int h = 0; h < 2; ++h) for (int i = spent_; i < kPiece; ++i) give_[h][i] *= room / peak;
        lim_ = (std::min)(lim_, room / (std::max)(held_peak_, 1.f));
    }
    double sum[Buses + 3] = {};
    float top = 0, less = 1;
    int loud = 0;
    for (size_t done = 0; done < frames;) {
        if (spent_ == kPiece) {
            float bus[Buses][2][kPiece] = {}, send[kPiece] = {}, mix[2][kPiece] = {};
            const bool silent = !live && master_ <= 0;
            const float m0 = master_, goal = live ? goal_ : 0.f;
            master_ += clamp(goal - master_, -float(kPiece) / (kRate * .15f), float(kPiece) / (kRate * .30f));
            const float dm = (master_ - m0) / kPiece;
            // BANG. Dialogue is mixed separately. Compensate cries by half the trim in dB.
            focus_ = clamp(focus_ + float(kPiece)/kRate*(s.armed && live ? 1.25f : -1.f/3),0.f,1.f);
            street_ = std::exp(-.69077553f*focus_);
            cry_ = 1/std::sqrt(street_);
            loud = 0;
            if (!silent) for (Voice& v : voices_) if (v.on) {
                const int b = v.now.bus < Buses ? v.now.bus : 0;
                voice(*v.source, v, bus[b][0], bus[b][1], send);
                ++loud;
            }
            for (int b = 0; b < Buses; ++b) for (int i = 0; i < kPiece; ++i) {
                sum[b] += bus[b][0][i] * bus[b][0][i] + bus[b][1][i] * bus[b][1][i];
                mix[0][i] += bus[b][0][i]; mix[1][i] += bus[b][1][i];
            }
            // Echoes off what stands round, then the tail of the place.
            const Room& q = s.room;
            const float ec = one_pole(q.cut), tc = one_pole(q.bright);
            const float decay = clamp(q.tail, .15f, 6.f);
            if (decay_ != decay) {
                decay_ = decay;
                for (int i = 0; i < kDelays; ++i) comb_gain_[i] = std::pow(10.f, -3.f * float(comb_[i].size()) / (kRate * decay));
            }
            for (int i = 0; i < kPiece && !silent; ++i) {
                send_low_ += .012f * (send[i] - send_low_);                         // walls do not echo what is longer than they
                const float x = send[i] - send_low_;
                line_[at_ & (kLine - 1)] = x;
                float el = 0, er = 0;
                for (int t = 0; t < kTaps; ++t) {
                    Echo& e = echo_[t];
                    if (e.to <= 0) continue;
                    const auto tap = [&](float d) { return line_[(at_ - unsigned(d)) & (kLine - 1)]; };
                    float y = tap(e.to);
                    if (e.mix < 1) { y = tap(e.from) + (y - tap(e.from)) * e.mix; e.mix = (std::min)(1.f, e.mix + 1.f / 3300); }
                    e.gain += .0006f * (q.tap[t].gain - e.gain);
                    e.side += .0006f * (q.tap[t].side - e.side);
                    e.low += ec * (y - e.low);
                    y = e.low * e.gain;
                    el += y * (1 - .75f * e.side); er += y * (1 + .75f * e.side);
                }
                float d[kDelays], all = 0;
                for (int k = 0; k < kDelays; ++k) {
                    d[k] = comb_[k][comb_at_[k]];
                    comb_low_[k] += tc * (d[k] - comb_low_[k]);
                    d[k] = comb_low_[k] * comb_gain_[k];
                    all += d[k];
                }
                all *= 2.f / kDelays;                                               // Householder: everything goes everywhere
                const float in = x * .5f + (el + er) * .22f;
                for (int k = 0; k < kDelays; ++k) {
                    comb_[k][comb_at_[k]] = d[k] - all + (k & 1 ? -in : in) + 1e-12f;
                    if (++comb_at_[k] == comb_[k].size()) comb_at_[k] = 0;
                }
                wet_ += .0006f * (q.wet - wet_);
                const float wl = (d[0] - d[2] + d[4] - d[6]) * wet_ + el, wr = (d[1] - d[3] + d[5] - d[7]) * wet_ + er;
                mix[0][i] += wl; mix[1][i] += wr;
                sum[Buses] += wl * wl + wr * wr;
                ++at_;
            }
            // Wind: the thump of it in the ears, its body, and the note a corner blows.
            const Wind& w = s.wind;
            if (!silent && (w.low + w.body + w.howl + wind_.low + wind_.body + wind_.howl) > .0005f) {
                const float gl = std::tan(kPi * 95.f / kRate), gb = std::tan(kPi * (330.f + 260.f * wind_.body) / kRate);
                const float gh = std::tan(kPi * clamp(wind_.pitch, 120.f, 2500.f) / kRate);
                for (int i = 0; i < kPiece; ++i) {
                    constexpr float t = .0004f;
                    wind_.low += t * (w.low - wind_.low); wind_.body += t * (w.body - wind_.body); wind_.howl += t * (w.howl - wind_.howl);
                    wind_.pitch += t * (w.pitch - wind_.pitch); wind_.side += t * (w.side - wind_.side);
                    const float both = noise();
                    for (int h = 0; h < 2; ++h) {
                        const float x = noise() * 26000.f, ear = 1.f + (h ? .45f : -.45f) * wind_.side;
                        const float y = (low_[h].band(x, gl, 1.1f) * wind_.low * 1.5f + body_[h].band(x, gb, 1.f) * wind_.body * .42f) * ear +
                                        howl_[h].band(x * .5f + both * 13000.f, gh, .13f) * wind_.howl * 1.6f * ear;
                        mix[h][i] += y;
                        sum[Buses + 1] += y * y;
                    }
                }
            }
            // Also catch the old reflections and retiring voices as the ear goes under.
            if (s.submerged || water_ > .0001f) {
                for (int i=0; i<kPiece; ++i) {
                    water_ += .002f * ((s.submerged ? 1.f : 0.f) - water_);
                    for (int h=0; h<2; ++h) {
                        float& x = mix[h][i];
                        muffled_[h] += .106f * (x - muffled_[h]);
                        x += water_ * (muffled_[h] - x);
                    }
                }
            }
            // The limiter sees one piece ahead, so it has turned down before the peak is there.
            float peak = 0, all = 0;
            for (int h = 0; h < 2; ++h) for (int i = 0; i < kPiece; ++i) {
                mix[h][i] *= (m0 + dm * float(i + 1)) * street_; // BANG
                all += std::fabs(mix[h][i]);
                peak = (std::max)(peak, std::fabs(mix[h][i]));
                sum[Buses + 2] += mix[h][i] * mix[h][i];
            }
            if (!(all < 1e9f)) {                                // no number: one of the filters has been fed with one
                wipe();
                memset(mix, 0, sizeof mix);
                peak = 0;
                for (double& q_ : sum) q_ = 0;
            }
            // The game's own sounds are in the buffer already: together we stay below the top as well.
            const float need = (std::min)(1.f, room_for(done, done + 2 * size_t(kPiece)) / (std::max)((std::max)(peak, held_peak_), 1.f));
            const float next = need < lim_ ? need : (std::min)(need, lim_ + (1.f - lim_) * .010f + .00002f);
            for (int h = 0; h < 2; ++h) for (int i = 0; i < kPiece; ++i)
                give_[h][i] = held_[h][i] * (lim_ + (next - lim_) * float(i + 1) / kPiece);
            memcpy(held_, mix, sizeof held_);
            held_peak_ = peak; lim_ = next;
            top = (std::max)(top, peak); less = (std::min)(less, next);
            spent_ = 0;
        }
        const size_t n = (std::min)(frames - done, size_t(kPiece - spent_));
        for (size_t i = 0; i < n; ++i) for (int h = 0; h < 2; ++h) {
            int16_t& o = stereo[(done + i) * 2 + size_t(h)];
            // JOY sound. The safety floor of the look-ahead limiter still allows
            // 7000 counts over a loud host sample. Round only that excess.
            const float add = give_[h][size_t(spent_) + i];
            if (add == 0) continue;
            const float combined = float(o) + add;
            const float high = std::fabs(combined) - 29500.f;
            o = int16_t(high > 0 ? std::copysign(29500.f + high / (1 + high / 3000.f), combined) : combined);
        }
        spent_ += int(n);
        done += n;
    }
    if (!live && master_ <= 0) for (Voice& v : voices_) v.on = false;
    const float ms = std::chrono::duration<float, std::milli>(std::chrono::steady_clock::now() - t0).count();
    const auto more = [](std::atomic<double>& a, double v) { a.store(a.load(std::memory_order_relaxed) + v, std::memory_order_relaxed); };
    for (int b = 0; b < Buses + 3; ++b) more(sum_[b], sum[b]);
    seen_.store(seen_.load(std::memory_order_relaxed) + frames * 2, std::memory_order_relaxed);
    top_.store((std::max)(top_.load(std::memory_order_relaxed), top), std::memory_order_relaxed);
    less_.store((std::min)(less_.load(std::memory_order_relaxed), less), std::memory_order_relaxed);
    ms_.store((std::max)(ms_.load(std::memory_order_relaxed), ms), std::memory_order_relaxed);
    loud_.store((std::max)(loud_.load(std::memory_order_relaxed), loud), std::memory_order_relaxed);
}

Meter Mixer::meter() {
    Meter m{};
    const double n = double((std::max)(uint64_t(1), seen_.exchange(0))) * kFull * kFull;
    for (int b = 0; b < Buses + 3; ++b) m.rms[b] = float(10 * std::log10(sum_[b].exchange(0) / n + 1e-12));
    m.peak = 20 * std::log10(top_.exchange(0) / kFull + 1e-6f);
    m.reduced = 20 * std::log10((std::max)(less_.exchange(1), 1e-4f));
    m.ms = ms_.exchange(0);
    m.voices = loud_.exchange(0);
    return m;
}
} }
