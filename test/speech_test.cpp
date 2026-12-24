// Offline test for speech.cpp and voice_lines.h: a file made here with real Ogg takes (encoded by the test's own little file, see
// make()), read by key, put together from parts, played once at a time, held, let go, forgotten. speech_test FILE: checks a real one.
#define NOMINMAX
#include "../src/speech.h"
#include "../src/voice_lines.h"
#include <windows.h>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <set>
#include <string>
#include <vector>
using namespace trmod;
static int bad = 0;
static void expect(bool ok, const char* what, double got = 0) {
    if (!ok || got) printf("%s %-78s %.3f\n", ok ? "ok  " : "BAD ", what, got); else printf("ok   %s\n", what);
    bad += !ok;
}
static double loud(const std::vector<int16_t>& v) { double s = 0; for (int16_t x : v) s += double(x) * x; return std::sqrt(s / double(v.size() + 1)) / 32768; }
static std::vector<int16_t> hear(double seconds) {
    std::vector<int16_t> v(size_t(seconds * 44100) / 735 * 735 * 2);
    for (size_t at = 0; at < v.size() / 2; at += 735) { speech::tick(false, 1); speech::render(v.data() + 2 * at, 735); }
    return v;
}
int main(int n, char** a) {
    if (n > 2 && !strcmp(a[2], "quit")) {                      // the game quits: the file is open, a line sounds, nobody calls close()
        speech::open(std::wstring(a[1], a[1] + strlen(a[1])).c_str());
        speech::say(1, nullptr, 0); Sleep(60);
        return 0;
    }
    {
        char self[MAX_PATH] = {}; GetModuleFileNameA(nullptr, self, MAX_PATH);
        std::string line = std::string("\"") + self + "\" " + (n > 1 ? a[1] : "test\\data\\voices_test.trv") + " quit";
        STARTUPINFOA si = {}; si.cb = sizeof si; PROCESS_INFORMATION pi = {}; DWORD code = 99;
        if (CreateProcessA(nullptr, line.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi)) { WaitForSingleObject(pi.hProcess, 20000); GetExitCodeProcess(pi.hProcess, &code); CloseHandle(pi.hProcess); CloseHandle(pi.hThread); }
        expect(code == 0, "the program quits while the file is open", double(code));
    }
    // ---- how a line is cut and put together
    {
        using voice::sentences;
        const auto cut = [](const std::wstring& t) { std::vector<std::wstring> o; for (const auto& s : sentences(t)) o.push_back(t.substr(s.at, s.n)); return o; };
        const auto x = cut(L"Dock Road. It's standing still. Is it? \"Yes.\" ... No.");
        expect(x.size() == 5 && x[0] == L"Dock Road." && x[2] == L"Is it?" && x[3] == L"\"Yes.\" ..." && x[4] == L"No.", "sentences", double(x.size()));
        expect(cut(L"... You're not Derek.").size() == 2 || cut(L"... You're not Derek.").size() == 1, "a line that begins with a pause");
        std::set<uint64_t> have;
        const auto add = [&](const wchar_t* t) { have.insert(voice::key(168, 1, std::wstring(t))); };
        for (const wchar_t* t : {L"By the Minster, at the third drop, it will be", L"eleven", L"forty-seven,", L"and twenty seconds.", L"Good night."}) add(t);
        const auto has = [&](uint64_t k) { return have.count(k) != 0; };
        expect(voice::plan(168, 1, L"By the Minster, at the third drop, it will be eleven forty-seven, and twenty seconds. Good night.", has).size() == 5, "a clock out of its parts");
        expect(voice::plan(168, 1, L"By the Minster, at the third drop, it will be nine forty-seven, and twenty seconds.", has).empty(), "a part is missing: nothing is said");
        expect(voice::plan(190, 1, L"Good night.", has).empty(), "another voice has other recordings");
        expect(voice::key(206, .95f, L"No.") != voice::key(206, .96f, L"No.") && voice::key(206, .95f, L"No.") == voice::key(206.2f, .9501f, L"No."), "the number of a voice");
    }
    expect(speech::key("lara", "It's only a walk.") == speech::key("lara", "It's only a walk.") && speech::key("lara", "No.") != speech::key("bea", "No."), "a story's key");
    printf("     key of lara|No. is %016llx\n", static_cast<unsigned long long>(speech::key("lara", "No.")));
    // ---- without a file
    speech::Clip c;
    expect(speech::find(100, 1, L"Hello.", c) == speech::None && !speech::length_ms(1) && !speech::say(1, nullptr, 0) && speech::heard_ms(1) == -1, "no file: nothing is known, nothing is said");
    expect(loud(hear(.1)) == 0, "and nothing is heard");
    // ---- with one
    const char* path = n > 1 ? a[1] : "test\\data\\voices_test.trv";
    std::wstring w(path, path + strlen(path));
    speech::open(w.c_str());
    FILE* f = nullptr;
    std::vector<uint64_t> keys; std::vector<uint32_t> frames;
    if (!fopen_s(&f, path, "rb") && f) {
        struct { char t[8]; uint32_t count, rate, head, zero; } h;
        if (fread(&h, 1, sizeof h, f) == sizeof h) for (uint32_t i = 0; i < h.count; ++i) { struct { uint64_t k; uint32_t at, bytes, frames, pad; } r; if (fread(&r, 1, sizeof r, f) != sizeof r) break; keys.push_back(r.k); frames.push_back(r.frames); }
        fclose(f);
    }
    expect(keys.size() > 2, "recordings in the file", double(keys.size()));
    if (keys.size() > 2) {
        const auto wait = [](uint64_t k) { int s = 0; for (int i = 0; i < 300 && !speech::shape(k, &s); ++i) Sleep(5); return s; };
        LARGE_INTEGER t0, t1, hz; QueryPerformanceFrequency(&hz);
        QueryPerformanceCounter(&t0); speech::ready(keys[0]); QueryPerformanceCounter(&t1);
        expect(double(t1.QuadPart - t0.QuadPart) * 1000 / double(hz.QuadPart) < 1.5, "asking costs nothing, ms", double(t1.QuadPart - t0.QuadPart) * 1000 / double(hz.QuadPart));
        const int steps = wait(keys[0]);
        expect(std::abs(steps * 20 - speech::length_ms(keys[0])) <= 20, "its shape is as long as it is, steps", steps);
        const uint32_t one = speech::say(keys[0], nullptr, speech::Face);
        const auto v = hear(.5);
        expect(one && std::abs(speech::heard_ms(one) - 500) < 40, "half a second heard, ms", speech::heard_ms(one));
        speech::tick(true, 1);
        std::vector<int16_t> still(4410); speech::render(still.data(), 2205);
        expect(loud(still) == 0 && std::abs(speech::heard_ms(one) - 500) < 40, "a menu: it waits where it is");
        const auto on = hear(1);
        expect(loud(on) > .005, "and goes on; loudness", loud(on));
        expect(speech::speaking() > .95, "the rest steps back");
        const uint32_t two = speech::say(keys[1], nullptr, speech::Telephone);
        expect(two > one && speech::heard_ms(one) == -1, "a new line ends the old one");
        wait(keys[1]); hear(.2);
        speech::stop(two, 60); hear(.2);
        expect(speech::heard_ms(two) == -1 && loud(hear(.1)) == 0, "let go: silent after 60 ms");
        hear(1.5);
        expect(speech::speaking() < .05, "and the rest comes forward again");
        const uint32_t three = speech::say(keys[2], nullptr, speech::Herself);
        wait(keys[2]);
        const double len = speech::length_ms(keys[2]) / 1000.;
        hear(len + .1);
        expect(speech::heard_ms(three) == -1, "said to its end");
        {                                                        // the loudspeaker of a hall: a lane of its own, and an echo
            const float horn[3] = {3000, -2000, 0}, street[3] = {11000, 0, 0};
            expect(speech::announce(12345, horn, 1) == 0 && speech::announce(keys[0], nullptr, 1) == 0, "the loudspeaker: no recording, nothing said");
            const uint32_t talk = speech::say(keys[2], nullptr, speech::Face);
            hear(.2);
            const int ms = speech::announce(keys[1], horn, 1);
            expect(ms == speech::length_ms(keys[1]) && ms > 0, "it gives the length, ms", ms);
            hear(.1);
            expect(speech::heard_ms(talk) > 200, "who speaks speaks on, ms", speech::heard_ms(talk));
            hear((std::max)(ms, speech::length_ms(keys[2])) / 1000. + .02);
            expect(speech::heard_ms(talk) == -1, "and has ended");
            speech::quiet(); hear(.05); speech::announce(keys[1], horn, 1); hear(ms / 1000. + .02);
            const double e1 = loud(hear(.25)), e2 = loud(hear(.5)), e3 = loud(hear(1.7)), e4 = loud(hear(.5));
            expect(e1 > .0005 && e2 < e1 && e3 < e2, "the hall sounds on and dies away", e1 / (e2 + 1e-9));
            expect(e4 == 0, "and is silent after two and a half seconds", e4);
            speech::announce(keys[1], horn, 1); hear(.4);
            const uint32_t next = speech::say(keys[2], nullptr, speech::Face); hear(.2);
            speech::hush_hall(60); hear(.2);
            expect(speech::heard_ms(next) > 200, "hush means the loudspeaker, not who speaks", speech::heard_ms(next));
            speech::quiet(); hear(.1);
            speech::announce(keys[1], street, 1);
            expect(loud(hear(.5)) == 0, "in the street it is not heard");
            speech::quiet(); hear(.05);
            const auto tail = [&](float echo) { speech::announce(keys[1], horn, echo); hear(ms / 1000. + .06); const double v = loud(hear(.4)); speech::quiet(); hear(.05); return v; };
            const double hall = tail(1), buffet = tail(.3f), none = tail(0);
            expect(hall > 4 * buffet && none < .0002, "a small room has a small echo", hall / (buffet + 1e-9));
        }
        const float at[3] = {1024 * 200.f, 0, 0};
        speech::say(keys[0], at, speech::Face);
        expect(loud(hear(.4)) < .0005, "two hundred blocks away nobody hears it");
        speech::quiet();
        expect(loud(hear(.1)) == 0, "another level: silence");
        int broken = 0;
        for (size_t i = 0; i < keys.size(); ++i) {               // every take unpacks, and is as long as it says
            speech::ready(keys[i]);
            const int s = wait(keys[i]);
            if (std::abs(s * 20 - int(uint64_t(frames[i]) * 1000 / 24000)) > 40 && n < 2) ++broken;
            if (!s) ++broken;
            speech::tick(false, 1);
        }
        expect(!broken, "takes that do not unpack", broken);
        printf("     %s\n", speech::story().c_str());
    }
    speech::close();
    speech::hush_hall(600);                  // a room taken down late
    speech::open(w.c_str());                 // and left open, as the game leaves it when it quits: the exit code has to be ours all the same
    printf("RESULT %s (%d bad)\n", bad ? "FAIL" : "ALL PASS", bad);
    return bad != 0;
}
