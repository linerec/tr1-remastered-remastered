// The recordings of what the machines say (telephones, radio, television, the museum): how a line finds its own. Pure.
// A recording belongs to a voice and to the English words, by a number made of both; so nothing moves when lines are put
// in or mended, and a changed word is a line without a recording until it has been spoken again. Which recordings there
// are is known to voice_book.cpp; without it (tests, no file) a line has the length one reckons with.
#pragma once
#include <atomic>
#include <cstdint>
#include <string>
#include <vector>

namespace trmod { namespace voice {
// ---- the number of a piece of speech: FNV-1a of the voice's pitch and size (exchange.h's Voice) and the words
inline uint64_t key(float hz, float size, const wchar_t* text, size_t n) {
    uint64_t h = 14695981039346656037ull;
    const auto put = [&](uint32_t c) { h = (h ^ (c & 255)) * 1099511628211ull; };
    const uint32_t a = uint32_t(hz + .5f), b = uint32_t(size * 100 + .5f);
    put(a); put(a >> 8); put(b); put(b >> 8);
    for (size_t i = 0; i < n; ++i) put(uint32_t(text[i]));
    return h;
}
inline uint64_t key(float hz, float size, const std::wstring& t) { return key(hz, size, t.data(), t.size()); }

struct Span { size_t at, n; };
// ---- the sentences of a line, without the blanks between them. "... " belongs to what comes before it.
inline std::vector<Span> sentences(const std::wstring& t) {
    std::vector<Span> out;
    size_t from = 0;
    while (from < t.size() && t[from] == L' ') ++from;
    for (size_t i = from; i < t.size(); ++i) {
        const wchar_t c = t[i];
        if (c != L'.' && c != L'?' && c != L'!') continue;
        size_t k = i + 1;
        while (k < t.size() && (t[k] == L'.' || t[k] == L'?' || t[k] == L'!' || t[k] == L'"' || t[k] == L'\'')) ++k;
        while (k + 3 < t.size() && t[k] == L' ' && t[k + 1] == L'.' && t[k + 2] == L'.' && t[k + 3] == L'.') k += 4;
        if (k < t.size() && t[k] != L' ') { i = k - 1; continue; }
        out.push_back({from, k - from});
        from = k;
        while (from < t.size() && t[from] == L' ') ++from;
        i = from ? from - 1 : 0;
    }
    if (from < t.size()) out.push_back({from, t.size() - from});
    return out;
}
constexpr double kBetween = .30, kJoin = .02;             // seconds between two sentences, and between two parts of one

// ---- the pieces a line is put together from: the whole of it, else sentence by sentence, else (a clock, a number read out)
// the longest parts that are there, cut between words. has(key): there is such a recording. Empty: the line cannot be said.
struct Part { uint64_t key; double gap; };                // gap: the silence after it
template <class Has> std::vector<Part> plan(float hz, float size, const std::wstring& t, Has has) {
    std::vector<Part> out;
    // The recorded bulletin and the director are inserts on any show.
    if (t == L"I've nothing to say. Is that thing still running?" && has(0x18d4cd3d33314dadull)) return {{0x18d4cd3d33314dadull, 0}};
    if (t == L"Radio Kingsmere. The Beacon Halt log has come to light. The company declined to comment." && has(0x296fc4e84386f11cull)) return {{0x296fc4e84386f11cull, 0}};
    const uint64_t whole = key(hz, size, t);
    if (has(whole)) { out.push_back({whole, 0}); return out; }
    const auto list = sentences(t);
    for (const Span& s : list) {
        const uint64_t one = key(hz, size, t.data() + s.at, s.n);
        if (has(one)) { out.push_back({one, kBetween}); continue; }
        size_t at = s.at, end = s.at + s.n;
        while (at < end) {
            size_t to = end;
            uint64_t k = 0;
            for (;;) {
                k = key(hz, size, t.data() + at, to - at);
                if (has(k)) break;
                do --to; while (to > at && t[to] != L' ');
                if (to <= at) { out.clear(); return out; }
            }
            out.push_back({k, kJoin});
            at = to;
            while (at < end && t[at] == L' ') ++at;
        }
        out.back().gap = kBetween;
    }
    if (!out.empty()) out.back().gap = 0;
    return out;
}
// ---- how long it takes, for whoever plans ahead (exchange.cpp, citytape.cpp, teletext.cpp): 0, not recorded
using Length = double (*)(float hz, float size, const std::wstring& text);
inline std::atomic<Length>& length_hook() { static std::atomic<Length> f{nullptr}; return f; }
inline double length(float hz, float size, const std::wstring& text) { const Length f = length_hook().load(); return f ? f(hz, size, text) : 0.; }
} }  // namespace trmod::voice
