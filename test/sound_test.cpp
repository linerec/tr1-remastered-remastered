// No audio device: generated RIFF fixtures and the same mixer used by waveOutWrite.
#include "../src/sound_mix.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>
using namespace trmod::sound;
static int failures = 0;
int sound_runtime_tests();
static void check(bool ok, const char* name) { printf("[%s] %s\n", ok ? "PASS" : "FAIL", name); if (!ok) ++failures; }
using Bytes = std::vector<uint8_t>;
static void u16(Bytes& b, unsigned v) { b.push_back(static_cast<uint8_t>(v)); b.push_back(static_cast<uint8_t>(v >> 8)); }
static void u32(Bytes& b, unsigned v) { u16(b, v); u16(b, v >> 16); }
static void tag(Bytes& b, const char* s) { b.insert(b.end(), s, s + 4); }
static void chunk(Bytes& b, const char* s, const Bytes& data) {
    tag(b, s); u32(b, static_cast<unsigned>(data.size())); b.insert(b.end(), data.begin(), data.end()); if (data.size() & 1) b.push_back(0);
}
static Bytes wav(int format, int channels, int rate, const Bytes& data, int align = 0, unsigned fact = 0) {
    Bytes fmt, body, result;
    if (!align) align = channels * 2;
    u16(fmt, format); u16(fmt, channels); u32(fmt, rate); u32(fmt, rate * align); u16(fmt, align); u16(fmt, format == 1 ? 16 : 4);
    if (format == 0x11) { u16(fmt, 2); u16(fmt, 1 + (align - channels * 4) * 2 / channels); }
    tag(body, "WAVE"); chunk(body, "JUNK", {1,2,3}); chunk(body, "fmt ", fmt);
    if (fact) { Bytes f; u32(f, fact); chunk(body, "fact", f); }
    chunk(body, "data", data); tag(result, "RIFF"); u32(result, static_cast<unsigned>(body.size())); result.insert(result.end(), body.begin(), body.end()); return result;
}
static Clip constant(int value, int rate = 44100, int channels = 1, size_t frames = 44100) {
    Clip c; c.rate = rate; c.channels = channels; c.pcm.assign(frames * channels, static_cast<int16_t>(value)); return c;
}
static Bank bed(Clip clip) {
    Bank b; Entry e; e.bed = true; e.id = "wind"; e.where = {"everywhere"}; e.fade = 100; e.clips.push_back(std::move(clip)); b.entries.push_back(std::move(e)); return b;
}
static State state(const Bank& b) { State s; s.bank = &b; s.tick = 1000; s.active = true; s.level = 0; s.outside = true; return s; }
static std::vector<int16_t> render(Mixer& m, const State& s, size_t frames, uint64_t now = 1000, int16_t initial = 0) {
    std::vector<int16_t> out(frames * 2, initial); m.render(out.data(), frames, s, now); return out;
}
static int peak(const std::vector<int16_t>& v) { int p = 0; for (int16_t s : v) p = (std::max)(p, std::abs(static_cast<int>(s))); return p; }
static int jump(const std::vector<int16_t>& v) { int p = 0; for (size_t i = 2; i < v.size(); i += 2) p = (std::max)(p, std::abs(int(v[i]) - v[i-2])); return p; }
int main() {
    Bank b;
    parse("\xEF\xBB\xBF[level]\nlevel=0 ; home\n[space church]\nrooms=88 89\narea=112 76 124 88\nheight=-10000 3000\nreverb=hall 3\n[space outside]\nwhere=outdoors\nreverb=off\n[bed wind]\nfile=wind.wav\nwhere=outdoors church\nvolume=40\nfade=2000\nnear=167 84\nrange=12 45\nbus=sfx\nstart=resume\n[sound bell]\nfile=bell.wav\nfile=bell2.wav\nat=117.5 81.25 -9000\nrange=8 140\nvolume=90\nbus=music\n", "home.sound", b);
    check(b.problems.empty() && b.spaces.size() == 2 && b.entries.size() == 2, "contract B parses with BOM and comments");
    check(b.entries[1].files.size() == 2 && b.entries[1].music && b.entries[1].at.y == -9000.0f / 1024, "variants, bus, coordinate units");
    check(choose_space(b, 0, 88, {}, true) == 0 && choose_space(b, 0, 2, {117,0,81}, true) == 0, "rooms OR inclusive area, explicit space wins outdoors fallback");
    check(choose_space(b, 0, 88, {0,10,0}, true) == 1 && choose_space(b, 1, 88, {}, true) == -1, "height and level restrict spaces");
    check(choose_space(b, 0, 1, {}, false) == -1, "unclaimed indoor space keeps stock reverb");
    Bank bad;
    parse("[sound bad]\nfile=../bad.wav\nvolume=nan\n[space bad]\nrooms=-1\nreverb=hall 9\n[bed bad]\nfile=ok.wav\nrange=9 2\n[bogus x]\nx=1\n", "bad.sound", bad);
    check(bad.entries.empty() && bad.spaces.empty() && bad.problems.size() >= 5 && bad.problems[0].find("bad.sound:2:") == 0, "invalid sections rejected with source line diagnostics");
    Bank duplicate;
    parse("[sound a]\nfile=a.wav\n[sound a]\nfile=b.wav\n[level]\nlevel=1\n[sound a]\nfile=c.wav\n", "duplicate.sound", duplicate);
    check(duplicate.entries.size() == 2 && duplicate.problems.size() == 1, "duplicate ids rejected within a level, allowed across levels");
    Bank limit;
    for (int i = 0; i < 66; ++i) parse("[sound s" + std::to_string(i) + "]\nfile=a.wav\n", "limit.sound", limit);
    check(limit.entries.size() == kMaxSounds && limit.problems.size() == 2, "bounded voice count");

    std::vector<Room> rooms(5); rooms[0].flags = 0x100;
    rooms[1].sectors = {{0,0},{0,255},{0,255},{0,255},{0,255}};
    rooms[2].sectors = {{0,1}}; rooms[3].sectors = {{0,0},{0,255},{0,255},{0,255},{0,255},{0,255}};
    rooms[4].flags = 0x28; rooms[4].sectors = {{-127,0},{0,255}};
    check(classify(rooms) == std::vector<uint8_t>({0,0,0,1,1}), "sky and iterative upward fifth-of-floor rule, walls excluded, wind flag insufficient");
    Hold hold;
    check(hold.update(0,1000) == 0 && hold.update(1,1010) == 0 && hold.update(0,1100) == 0 && hold.update(1,1200) == 0 && hold.update(1,1499) == 0 && hold.update(1,1500) == 1, "doorway hold rejects flutter and changes after 300 ms");
    check(distance_gain(0,8,140) == 1 && distance_gain(140,8,140) == 0 && std::abs(distance_gain(74,8,140)-0.5f) < 0.0001f, "smooth distance attenuation endpoints and midpoint");
    check(pan({}, {1,0,0}, 0,1) == 1 && pan({}, {-1,0,0},0,1) == -1 && pan({}, {0,0,1},0,1) == 0 && pan({}, {1,0,0},1,0) == 0, "pan follows camera facing");

    std::string error; Clip decoded;
    Bytes pcm; u16(pcm,0); u16(pcm,32767); u16(pcm,32768); u16(pcm,65535);
    for (int ch : {1,2}) for (int rate : {22050,44100}) {
        check(decode_wav(wav(1,ch,rate,pcm),decoded,error) && decoded.pcm == std::vector<int16_t>({0,32767,-32768,-1}) && decoded.rate == rate && decoded.channels == ch, "PCM16 mono/stereo rates, signs and padded unknown chunk");
    }
    for (int ch : {1,2}) for (int rate : {22050,44100}) {
        Bytes ima; u16(ima,1000); ima.push_back(0); ima.push_back(0);
        if (ch == 2) { u16(ima,static_cast<unsigned>(-1000)); ima.push_back(0); ima.push_back(0); }
        ima.insert(ima.end(), {0x11,0x11,0x11,0x11});
        if (ch == 2) ima.insert(ima.end(), {0x99,0x99,0x99,0x99});
        const bool ok = decode_wav(wav(0x11,ch,rate,ima,8*ch),decoded,error);
        bool samples = ok && decoded.pcm.size() == static_cast<size_t>(9*ch);
        if (samples) for (int i = 0; i < 9; ++i) {
            samples = samples && decoded.pcm[i*ch] == 1000+i;
            if (ch == 2) samples = samples && decoded.pcm[i*ch+1] == -1000-i;
        }
        check(samples, "IMA nibble order, predictors and stereo four-byte channel groups at both rates");
        check(decode_wav(wav(0x11,ch,rate,ima,8*ch,5),decoded,error) && decoded.pcm.size() == static_cast<size_t>(5*ch), "IMA fact trims padding");
        ima[2] = 89;
        check(!decode_wav(wav(0x11,ch,rate,ima,8*ch),decoded,error), "IMA invalid step index refused");
    }
    Bytes valid = wav(1,1,44100,pcm);
    bool rejected = true;
    for (size_t i = 0; i < valid.size(); ++i) { Bytes cut(valid.begin(), valid.begin()+i); rejected = rejected && !decode_wav(cut,decoded,error); }
    check(rejected, "every truncated PCM fixture refused");
    check(!decode_wav(wav(1,1,48000,pcm),decoded,error) && !decode_wav(wav(3,1,44100,pcm),decoded,error), "unsupported rate and format refused");

    Bank mixbank = bed(constant(12000)); State s = state(mixbank); Mixer mix;
    auto fade = render(mix,s,22050);
    check(fade[0] == 0 && fade.back() == 12000 && jump(fade) < 10, "equal-power fade and per-sample ramps have no steps");
    s.sfx = 0; auto mute = render(mix,s,4410);
    check(mute.back() == 0 && jump(mute) < 10, "bus change ramps to silence");
    s.sfx = 1; render(mix,s,4410);
    auto pause = render(mix,s,8820,1251);
    check(pause.back() == 0 && jump(pause) < 10 && peak(render(mix,s,4410,1500)) == 0, "stale ticks fade to silence after 250 ms");
    s.tick = 1500; auto resume = render(mix,s,8820,1500);
    check(resume[0] < 10 && resume.back() == 12000, "fresh ticks resume softly");
    s.active = false;
    check(render(mix,s,8820,1500).back() == 0, "title, disabled and other-game state silence");
    s.active = true; render(mix,s,8820,1500);
    check(render(mix,s,100,1500,30000).back() == 32767, "positive saturation");
    Bank negative = bed(constant(-12000)); Mixer neg; State ns = state(negative); render(neg,ns,22050);
    check(render(neg,ns,100,1000,-30000).back() == -32768, "negative saturation");

    Clip seam = constant(0,44100,1,4410);
    for (size_t i = 0; i < seam.pcm.size(); ++i) seam.pcm[i] = static_cast<int16_t>(-12000 + 24000 * static_cast<int>(i) / 4409);
    Bank seam_bank = bed(seam); Mixer seam_mix; State ss = state(seam_bank);
    auto loops = render(seam_mix,ss,44100);
    printf("loop seam: largest jump %d, peak %d\n", jump(loops), peak(loops));
    check(jump(loops) < 100 && peak(loops) > 9000, "badly cut loop seam crossfades without a step across ten loops");
    Clip ramp = constant(0,22050,1,22050);
    for (size_t i = 0; i < ramp.pcm.size(); ++i) ramp.pcm[i] = static_cast<int16_t>(i);
    Bank ramp_bank = bed(ramp); State rs = state(ramp_bank); Mixer ramp_mix;
    auto interp = render(ramp_mix,rs,12000);
    check(std::abs(int(interp[20002]) - 5000) <= 1 && std::abs(int(interp[20004]) - 5001) <= 1, "22050 Hz linear interpolation at 44100 output");

    Bank spatial = bed(constant(12000)); spatial.entries[0].bed = false; spatial.entries[0].positioned = true; spatial.entries[0].at = {1,0,0};
    State ps = state(spatial); ps.controls[0] = {1,0,true}; Mixer pm; auto positioned = render(pm,ps,10000);
    check(positioned[positioned.size()-2] == 0 && positioned.back() == 12000, "positional one-shot pans right");
    ps.forward_z = -1; auto turn = render(pm,ps,4410);
    check(turn[turn.size()-2] == 12000 && turn.back() == 0 && jump(turn) < 10, "playing one-shot pan updates smoothly");
    ps.controls[0] = {2,0,false}; auto stop = render(pm,ps,8820);
    check(stop.back() == 0 && stop[stop.size()-2] == 0 && jump(stop) < 10, "stop fades over a tenth of a second");
    render(pm,ps,100);
    ps.controls[0] = {3,0,true}; auto restart = render(pm,ps,4410);
    check(restart[restart.size()-2] > 11000, "one-shot can restart after stop");
    ps.eye = {200,0,0}; auto far = render(pm,ps,4410);
    check(far.back() == 0 && far[far.size()-2] == 0, "playing one-shot distance updates to silence");
    Bank short_bank = bed(constant(10000,44100,1,1000)); short_bank.entries[0].bed = false;
    State short_state = state(short_bank); short_state.controls[0] = {1,0,true}; Mixer short_mix;
    render(short_mix,short_state,4410);
    check(peak(render(short_mix,short_state,4410)) == 0, "finished one-shot never restarts from an unchanged snapshot");

    Clip tone = constant(0);
    for (size_t i = 0; i < tone.pcm.size(); ++i) tone.pcm[i] = static_cast<int16_t>(12000 * std::sin(i * 6.283185307 * 441 / 44100));
    Bank tone_bank = bed(tone); State ts = state(tone_bank); Mixer tone_mix; render(tone_mix,ts,22050);
    auto tail = render(tone_mix,ts,4410,1251);
    int crossings = 0; for (size_t i = 2; i < 4410; i += 2) crossings += (tail[i] >= 0) != (tail[i-2] >= 0);
    check(crossings > 35, "a pause fades the running sound, not one held sample");
    Bank side = bed(constant(12000)); side.entries[0].bed = false; side.entries[0].positioned = true; side.entries[0].at = {1,0,0};
    State sides = state(side); Mixer side_mix; render(side_mix,sides,8820);   // the mixer is up, nothing plays
    sides.controls[0] = {1,0,true}; auto first = render(side_mix,sides,2205);
    int wrong = 0, steepest = 0;
    for (size_t i = 0; i < first.size(); i += 2) wrong = (std::max)(wrong, std::abs(int(first[i])));
    for (size_t i = 3; i < first.size(); i += 2) steepest = (std::max)(steepest, std::abs(int(first[i]) - first[i-2]));
    check(wrong == 0, "a one-shot starts at its place, without leaking into the other ear");
    check(first[2 * 500 + 1] == 12000 && steepest < 50, "a one-shot reaches full level in its 10 ms attack, without a step");

    Bank outdoors = bed(constant(10000)); outdoors.entries[0].where = {"outdoors"}; State os = state(outdoors); os.outside = false; Mixer om;
    auto indoor = render(om,os,22050);
    check(indoor.back() == 1800, "outdoor bed remains muffled at 18 percent indoors");
    os.water = true; auto water = render(om,os,8820);
    check(std::abs(int(water.back()) - 810) <= 1, "underwater lowers the custom mix");
    Bank music_bank = bed(constant(10000)); music_bank.entries[0].music = true; State ms = state(music_bank); ms.music = 0.5f; ms.sfx = 0; ms.beds = 0.4f; Mixer mm;
    check(render(mm,ms,22050).back() == 2000, "music bus and configured bed volume multiply independently");
    Bank replacement = bed(constant(-10000)); ms.bank = &replacement;
    auto change = render(mm,ms,8820);
    check(change.back() == 0 && jump(change) < 10 && mm.bank() == &music_bank, "reload keeps old bank alive until silent");
    render(mm,ms,8820);
    check(mm.bank() == &replacement, "reload acknowledges new bank only after old voices stop");
    failures += sound_runtime_tests();
    printf(failures ? "RESULT: FAIL (%d)\n" : "RESULT: ALL PASS\n", failures);
    return failures ? 1 : 0;
}
