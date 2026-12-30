// Both clocks and the actual mixer. Stand in for the graphics card and feed alternating plateaus
// to the decoder's output slot so that even one wrong sample at a seek is easy to see.
#include "../src/sea_voice.cpp"
#include "../src/whale.cpp"
#include <cassert>
#include <cstdio>
#include <cstring>

namespace trmod {
std::atomic<int> missing{0};
void log(const char* fmt, ...) { if (strstr(fmt, "whale.ogg")) ++missing; }
const wchar_t* module_dir() { return L"build\\tests\\sea_voice_test\\empty"; }
float sound_volume(bool) { return 1; }
}
using namespace trmod;
using namespace trmod::seavoice;
static void APIENTRY poses(unsigned, ptrdiff_t, ptrdiff_t, const void*) {}
static void picture(double t, bool invited = false) { whale::step(t, 190, 810, 85, 0, invited); }
static void supply() {
    auto c = std::make_unique<Clip>();
    c->frames = kRate * 76;
    c->pcm.resize(size_t(c->frames) * 2);
    for (int i = 0; i < c->frames; ++i) {
        const int16_t value = i < 20*kRate ? 0 : i < 25*kRate ? 10000 : -10000;
        c->pcm[2*i] = c->pcm[2*i+1] = value;
    }
    g_busy = true;
    g_clip[Whale] = c.release();
    shore(true);
}
static std::vector<int16_t> hear(int frames, int16_t under = 0) {
    std::vector<int16_t> out(size_t(frames)*2, under);
    render(out.data(), frames);
    return out;
}
static bool silent(const std::vector<int16_t>& v) {
    return std::all_of(v.begin(), v.end(), [](int16_t a) { return a == 0; });
}
static void smooth(const std::vector<int16_t>& v) {
    for (size_t i = 2; i < v.size(); ++i) assert(std::abs(v[i]-v[i-2]) < 12);
}
int wmain(int argc, wchar_t** argv) {
    static_assert(Visit == 0 && Coin == 1 && Knock == 2 && Answer == 3 && Call == 4 && Whale == 5 && Whichs == 6);
    const wchar_t* const expected[] = {L"visit", L"coin", L"knock", L"answer", L"call", L"whale"};
    for (int i = 0; i < Whichs; ++i) assert(!wcscmp(name[i],expected[i]));
    if (argc == 2) {                                        // optional check of a newly mastered piece
        std::unique_ptr<const Clip> decoded(read(argv[1]));
        assert(decoded && decoded->frames == kRate * 76);
        auto hit = std::max_element(decoded->pcm.begin(), decoded->pcm.end(),
            [](int16_t a, int16_t b) { return std::abs(int(a)) < std::abs(int(b)); });
        const double t = double(hit-decoded->pcm.begin())/(2*kRate);
        assert(t > 29.4 && t < 31);
        printf("decoded %d frames, highest sample at %.3f s\n", decoded->frames, t);
    }
    whale::s.ok = true;
    whale::gl.NamedBufferSubData = poses;
    picture(0); shore(true);
    assert(!g_busy && !g_near && !whale::waiting());
    seaglow::current = .46f; picture(.1); assert(whale::waiting());
    seaglow::current = .1f;
    seashow::shared().on = true;
    whale::arm(); picture(.2,true); picture(4,true);
    assert(whale::waiting() && !whale::on());
    whale::ask(23, false); picture(5,true); assert(whale::at() < 0);
    seashow::shared().on = false;
    picture(6); assert(whale::at() == 23);
    supply();
    auto v = hear(4410);
    assert(v.front() < 10 && v.back() == 6800); smooth(v);
    // A seek of just over 150 ms across the boundary at 25. The old sound is still there at first.
    whale::ask(24.84,false); picture(6.1); hear(2205);
    whale::ask(25.05,false); picture(6.15); v = hear(2646);
    assert(v.front() == 6800 && std::abs(v[2204]) < 15 && v.back() == -6800); smooth(v);
    for (int i = 0; i < 6; ++i) { v = hear(2940); smooth(v); }
    assert(silent(v) && silent(hear(44100)) && silent(hear(44100)));
    picture(6.21); v = hear(4410); assert(v.back() == -6800); smooth(v);
    turned(1,0);
    for (int i = 1; i <= 10; ++i) { picture(6.21+i*.1); v = hear(4410,10000); }
    assert(std::abs(v[v.size()-2] - (5800-3944)) < 5 && std::abs(v.back() - (5800-9656)) < 5);
    turned(0,1);
    whale::ask(46,false); picture(8); hear(4410);
    for (int i = 1; i <= 10; ++i) { picture(8+i*.1); v = hear(4410,10000); }
    assert(std::abs(v.back()-3200) < 5);
    shore(false);
    v = hear(33075); assert(std::abs(v.back()+3400) < 10); smooth(v);
    v = hear(33075); assert(std::abs(v.front()+3400)<10 && v.back()==0); smooth(v);
    assert(!g_busy && !g_clip[Whale] && silent(hear(4410)));
    supply(); assert(hear(4410).back() == -6800);
    render(nullptr,0); assert(!g_busy);
    supply(); assert(hear(4410).back() == -6800);
    picture(39); shore(true); assert(!whale::on() && !g_near);
    hear(44100); assert(hear(23000).back() == 0 && !g_busy);
    whale::ask(24, true); picture(40); shore(true);
    for (int i = 0; i < 400 && g_busy; ++i) Sleep(5);
    assert(!g_busy && missing == 1);
    for (int i = 0; i < 20; ++i) { picture(41+i*.1); shore(true); assert(hear(2940,1000).back()==1000); }
    assert(missing == 1 && !g_busy && whale::at() == 24);
    whale::close(); assert(whale::at() < 0 && !whale::waiting());
    puts("PASS sea voice: order, evening, Visit, late, seek, hold, turn, town, leave, end, missing");
}
