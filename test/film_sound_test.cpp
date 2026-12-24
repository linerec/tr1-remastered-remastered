// The films' own mixer: beds that go on over a cut, blows that ring out, music that takes over, takes, the player's samples, the end.
#include "../src/film_sound.h"
#include "film_ogg_fixture.h"
#include "sound_ogg_fixture.h"

#include <windows.h>

#include <algorithm>
#include <cmath>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace trmod { void log(const char*, ...) {} }
using namespace trmod;
static int failures = 0;
static void check(bool ok, const char* what) { printf("[%s] %s\n", ok ? "PASS" : "FAIL", what); if (!ok) ++failures; }
static std::vector<uint8_t> riff(const std::vector<int16_t>& pcm, int ears, int rate) {
    const uint32_t n = uint32_t(pcm.size() * 2), h[11] = {0x46464952, 36 + n, 0x45564157, 0x20746D66, 16, uint32_t(1 | ears << 16), uint32_t(rate), uint32_t(rate * ears * 2), uint32_t(ears * 2 | 16 << 16), 0x61746164, n};
    std::vector<uint8_t> b(44 + n);
    memcpy(b.data(), h, 44); memcpy(b.data() + 44, pcm.data(), n);
    return b;
}
static void file(const std::wstring& path, const std::vector<uint8_t>& b) { FILE* f = nullptr; if (!_wfopen_s(&f, path.c_str(), L"wb") && f) { fwrite(b.data(), 1, b.size(), f); fclose(f); } }
static std::vector<int16_t> tone(double hz, double seconds, int ears, int height, int rate = 44100) {
    std::vector<int16_t> v(size_t(seconds * rate) * size_t(ears));
    for (size_t i = 0; i < v.size(); ++i) v[i] = int16_t(height * std::sin(6.283185307 * hz * double(i / size_t(ears)) / rate));
    return v;
}
static std::vector<int16_t> hear(double seconds, int16_t under = 0) {
    std::vector<int16_t> v(size_t(seconds * 44100) * 2, under);
    for (size_t at = 0; at < v.size() / 2; at += 735) filmsound::render(&v[at * 2], int((std::min)(size_t(735), v.size() / 2 - at)));
    return v;
}
static double much(const std::vector<int16_t>& v, double hz, int ear = 0) {     // height of that note in it
    double re = 0, im = 0;
    const size_t n = v.size() / 2;
    for (size_t i = 0; i < n; ++i) { const double w = 1 - std::cos(6.283185307 * i / n), a = 6.283185307 * hz * i / 44100.; re += v[2 * i + ear] * w * std::cos(a); im += v[2 * i + ear] * w * std::sin(a); }
    return 2 * std::sqrt(re * re + im * im) / n;
}
static int leap(const std::vector<int16_t>& v) { int m = 0; for (size_t i = 2; i < v.size(); ++i) m = (std::max)(m, std::abs(int(v[i]) - v[i - 2])); return m; }
static bool wait() { for (int i = 0; i < 400 && !filmsound::settled(); ++i) Sleep(5); filmsound::step(false); return filmsound::settled(); }

int main() {
    const std::wstring d = L"build\\film_sound_t";
    CreateDirectoryW(L"build", nullptr); CreateDirectoryW(d.c_str(), nullptr);
    file(d + L"\\wind_high.wav", riff(tone(200, 1, 2, 8000), 2, 44100));
    file(d + L"\\wind_wall.wav", riff(tone(310, 1, 2, 8000), 2, 44100));
    file(d + L"\\torch_on.wav", riff(tone(450, 1, 2, 8000), 2, 44100));
    file(d + L"\\blow.wav", riff(tone(1000, .5, 1, 8000), 1, 44100));
    file(d + L"\\half.wav", riff(tone(500, .5, 1, 8000, 22050), 1, 22050));
    for (int k = 1; k < 4; ++k) file(d + L"\\step_" + std::to_wstring(k) + L".wav", riff(tone(400 * k, .1, 1, 8000), 1, 44100));
    file(d + L"\\song.wav", riff(tone(600, 4, 2, 8000), 2, 44100));
    file(d + L"\\after.wav", riff(tone(700, 4, 2, 8000), 2, 44100));
    file(d + L"\\bad.wav", std::vector<uint8_t>(300, 7));
    file(d + L"\\packed.ogg", std::vector<uint8_t>(kOggFixture, kOggFixture + sizeof kOggFixture));
    file(d + L"\\round_ogg.ogg", std::vector<uint8_t>(kLoopFixture, kLoopFixture + sizeof kLoopFixture));
    file(d + L"\\both.wav", riff(tone(1000, .5, 1, 8000), 1, 44100));
    file(d + L"\\both.ogg", std::vector<uint8_t>(kOggFixture, kOggFixture + sizeof kOggFixture));
    file(d + L"\\torn.ogg", std::vector<uint8_t>(kOggFixture, kOggFixture + sizeof kOggFixture - 900));
    file(d + L"\\lies.ogg", std::vector<uint8_t>(300, 7));
    file(d + L"\\long.wav", riff(tone(350, 75, 1, 8000, 8000), 1, 8000));
    { auto two = tone(500, .4, 1, 8000); const auto then = tone(800, 3, 1, 8000); two.insert(two.end(), then.begin(), then.end()); file(d + L"\\two.wav", riff(two, 1, 44100)); }
    const char* const text = "# what they are\nwind_high loop vol .5\nwind_wall loop\ntorch_on loop shot\nyelp sfx 20 22\nhalf vol 2\nround_ogg loop\n";
    file(d + L"\\sounds.txt", std::vector<uint8_t>(text, text + strlen(text)));
    std::vector<uint8_t> sfx(512, 0xFF);
    { int16_t row[256]; std::fill(row, row + 256, int16_t(-1)); row[20] = 0; row[22] = 1; row[30] = 3; memcpy(sfx.data(), row, 512); }
    for (int k = 0; k < 4; ++k) { const auto r = riff(tone(900 + 100 * k, .2, 1, 8000), 1, 44100); sfx.insert(sfx.end(), r.begin(), r.end()); }
    file(d + L"\\MAIN.SFX", sfx);

    check(!filmsound::on() && !filmsound::play("blow"), "before it is opened nothing sounds and nothing breaks");
    auto still = hear(.1, 1000);
    check(*std::min_element(still.begin(), still.end()) == 1000 && *std::max_element(still.begin(), still.end()) == 1000, "without a film the game's own sound is left as it is");
    filmsound::open(d.c_str(), (d + L"\\MAIN.SFX").c_str());
    for (const char* n : {"wind_high", "wind_wall", "torch_on", "blow", "half", "step", "song", "after", "yelp", "bad", "nobody", "packed", "round_ogg", "both", "torn", "lies", "long"}) filmsound::ready(n);
    check(wait(), "all is unpacked");
    check(!filmsound::play("nobody") && !filmsound::play("bad") && !filmsound::play("..\\x") && !filmsound::play(""), "a name nobody knows, a broken file, a way through the disk: no");

    filmsound::play("wind_high", 1); filmsound::step(false); hear(.5);
    auto v = hear(1, 2000);
    check(std::fabs(much(v, 200) - 4000) < 200, "a bed at its own loudness, round and round without a seam");
    check(leap(v) < 200 && std::fabs(much(v, 0) / 2) < 60, "no click in it, and the game under it is silent");
    filmsound::play("wind_high", .5f); v = hear(.4); check(much(v, 200) > 2400, "it sinks, it is not turned down"); hear(.5); v = hear(1);
    check(std::fabs(much(v, 200) - 2000) < 120, "asked for again it goes on, only quieter");
    filmsound::play("wind_wall", 1); v = hear(.15); check(leap(v) < 600, "the next of the family takes over without a click");
    hear(.5); v = hear(1);
    check(much(v, 200) < 15 && std::fabs(much(v, 310) - 8000) < 300, "and then it is alone");

    filmsound::play("torch_on"); hear(.5); filmsound::cut(); filmsound::play("torch_on"); Sleep(140); filmsound::step(false); hear(.4); v = hear(.5);
    check(much(v, 450) > 7000 && much(v, 310) > 7000, "named again after the cut it goes on, and so does the wind that nobody named");
    filmsound::cut(); Sleep(140); filmsound::step(false); hear(.4); v = hear(.5);
    check(much(v, 450) < 20 && much(v, 310) > 7000, "not named again it is gone with its shot, the wind is not");
    filmsound::play("blow", 1); v = hear(.4); check(much(v, 1000) > 6500, "a blow is there at once");
    v = hear(.4); check(much(v, 1000) < 2600, "and over when it is over");
    filmsound::play("blow", 1); hear(.02); filmsound::play("blow", 0); hear(.08); v = hear(.2); check(much(v, 1000) < 30, "gain 0 cuts off what is played once");
    filmsound::play("half", .5f); v = hear(.4); check(much(v, 500) > 6500, "another rate, the same note");
    const float right[3] = {6, 0, 1}; filmsound::play("blow", 1, right); v = hear(.4);
    check(much(v, 1000, 1) > 3 * much(v, 1000, 0), "what is on the right is on the right");
    hear(.3);
    int last = -1, same = 0; bool all[3] = {};
    for (int i = 0; i < 24; ++i) {
        filmsound::play("step"); v = hear(.12); int k = 0;
        for (int j = 1; j < 3; ++j) if (much(v, 400 * (j + 1)) > much(v, 400 * (k + 1))) k = j;
        same += k == last; last = k; all[k] = true;
    }
    check(!same && all[0] && all[1] && all[2], "three takes, never the same twice running");
    filmsound::play("yelp"); v = hear(.2);
    check((std::max)({much(v, 900), much(v, 1000), much(v, 1100)}) > 5000, "the player's own samples by their numbers");

    filmsound::play("song", 1, nullptr, true); hear(1); v = hear(1); check(std::fabs(much(v, 600) - 8000) < 400, "music");
    filmsound::play("after", 1, nullptr, true); hear(.6); v = hear(1);
    check(much(v, 600) < 20 && std::fabs(much(v, 700) - 8000) < 400, "the next piece takes over");
    filmsound::play("song", 0, nullptr, true); hear(.1); v = hear(.5); check(much(v, 600) < 20 && much(v, 700) < 20, "gain 0 stops it dead");
    filmsound::play("after", 1, nullptr, true); hear(.3);
    filmsound::step(false, 1, .25f); hear(.3); v = hear(.5); check(std::fabs(much(v, 700) - 2000) < 200 && much(v, 310) > 7000, "the slider for music moves the music");
    filmsound::step(false, 1, 1, 1); hear(.8); v = hear(.5); check(std::fabs(much(v, 310) - 4000) < 300, "while somebody speaks it steps back by six decibels");
    filmsound::step(false); hear(.8); filmsound::play("blow"); check(filmsound::play("silence"), "silence is a word"); hear(.08); v = hear(.3);
    check(*std::max_element(v.begin(), v.end()) < 40 && *std::min_element(v.begin(), v.end()) > -40, "and it is silent: beds, blows, music");
    filmsound::play("wind_wall"); filmsound::play("after", 1, nullptr, true); hear(.4); v = hear(.5); check(much(v, 310) > 7000 && much(v, 700) > 7000, "until they are named again");
    filmsound::step(true); hear(.2); v = hear(.3); check(*std::max_element(v.begin(), v.end()) < 40, "paused it is silent");
    filmsound::step(false); hear(.8); v = hear(.5); check(much(v, 310) > 7000, "and goes on");
    v.clear(); for (int i = 0; i < 60; ++i) filmsound::play("blow", 2); v = hear(.1);
    check(*std::max_element(v.begin(), v.end()) <= 32767 && *std::min_element(v.begin(), v.end()) > -32768, "sixty at once: rounded, not torn");

    // Packed files.
    filmsound::play("silence"); hear(.1);
    filmsound::play("packed"); v = hear(.45); check(much(v, 440, 0) > 1500 && much(v, 660, 1) > 1500 && much(v, 660, 0) < 200, "an Ogg file, each ear its own");
    hear(.3); filmsound::play("round_ogg"); hear(.5); v = hear(2);
    check(std::fabs(much(v, 400) - 8000) < 300 && std::fabs(much(v, 400, 1) - 8000) < 300, "a packed loop, one ear for both");
    check(leap(v) < 560, "and its seam is not heard: no step greater than the wave's own");
    filmsound::play("silence"); hear(.1);
    filmsound::play("both"); v = hear(.2); check(much(v, 1000) > 5000, "the WAV goes before the Ogg");
    check(!filmsound::play("torn") && !filmsound::play("lies"), "a torn Ogg file and one that is none: no");
    filmsound::play("silence"); hear(.1);
    filmsound::play("long", 1, nullptr, true); for (int i = 0; i < 14; ++i) { filmsound::step(false); hear(5); } filmsound::step(false); v = hear(1); check(much(v, 350) > 5000, "a piece longer than a minute goes on after the minute");
    filmsound::play("silence"); hear(.1);
    filmsound::play("two", 1, nullptr, true); Sleep(700); check(wait(), "unpacked meanwhile"); hear(.12); v = hear(.2);
    check(much(v, 800) > 5000 && much(v, 500) < 300, "music that had to be unpacked first is where it would have been");
    filmsound::play("silence"); hear(.1);

    // The next film begins while the last one still falls: what lay under that one does not lie under this one.
    filmsound::play("wind_wall"); filmsound::play("song", 1, nullptr, true); filmsound::step(false); hear(.8);
    filmsound::end(400); hear(.1); filmsound::play("torch_on"); filmsound::step(false); hear(.6); v = hear(.5);
    check(much(v, 310) < 30 && much(v, 600) < 30, "a film that begins while another ends does not take over its wind and its music");
    check(much(v, 450) > 7000, "and has its own");
    filmsound::play("silence"); hear(.1);

    // The game stands still (its window put away): nobody calls step(), and the film's clock does not go on either.
    filmsound::play("two", 1, nullptr, true); filmsound::step(false); hear(.1);
    Sleep(900); hear(.1); v = hear(1); check(*std::max_element(v.begin(), v.end()) < 40, "while the game stands still a film is silent");
    filmsound::step(false); hear(.1); v = hear(.15); check(much(v, 500) > 4000 && much(v, 800) < 900, "and goes on where it was, with its picture");
    filmsound::play("silence"); hear(.1);

    filmsound::end(200); check(filmsound::on(), "it falls"); hear(.3); check(!filmsound::on(), "and is over");
    v = hear(.1, 1234); check(v.front() == 1234 && v.back() == 1234, "the game has its sound back");
    Sleep(2600); check(filmsound::story().find("0 takes") != std::string::npos, "the files are given back");
    filmsound::play("blow"); v = hear(.05); check(filmsound::on() && !leap(v), "a new film: asked for, not there yet");
    check(wait(), "there again"); v = hear(.3);
    check(much(v, 1000) > 5000, "what was ready a moment after it was wanted is still heard");
    filmsound::end(50); hear(.2); filmsound::close();
    printf(failures ? "FAILED: %d check(s)\n" : "RESULT: ALL PASS\n", failures);
    return failures ? 1 : 0;
}
