// No audio device: generated RIFF fixtures and the same mixer used by waveOutWrite.
#include "../src/sound_mix.h"
#include "../src/vorbis.h"
#include "sound_ogg_fixture.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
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
    for (size_t i = 0; i < kMaxSounds+2; ++i) parse("[sound s" + std::to_string(i) + "]\nfile=a.wav\n", "limit.sound", limit);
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
    const int full = render(mix,s,100,1500,30000).back();
    check(full > 31500 && full < 32700, "what is too much bends towards the top and does not reach it");
    Bank negative = bed(constant(-12000)); Mixer neg; State ns = state(negative); render(neg,ns,22050);
    const int low = render(neg,ns,100,1000,-30000).back();
    check(low < -31500 && low > -32700, "and towards the bottom");
    s.active = false; Mixer still; check(render(still,s,100,1500,31000).back() == 31000, "without a sound of ours the game's own is left as it is"); s.active = true;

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
    check(pm.cursor(0, 1) == 226 && pm.cursor(0, 2) == 0, "Mixed time belongs to one play");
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

    // The games' own tracks: `track = game:number`, room ranges, the indoor region, Ogg Vorbis streamed from memory.
    Bank tracks;
    parse("[space town]\nrooms = 102-104 119-121 7\nreverb = off\n[space outside]\nwhere = outdoors\nreverb = off\n[bed town]\ntrack = 3:73\nfile = wind.wav\nwhere = town\nbus = music\n[bed country]\ntrack = 3:120\nwhere = outside\n", "tracks.sound", tracks);
    check(tracks.problems.empty() && tracks.spaces.size() == 2 && tracks.entries.size() == 2, "track beds and room ranges parse");
    check(tracks.spaces[0].rooms == std::vector<int>({102,103,104,119,120,121,7}), "room ranges expand in order");
    check(tracks.entries[0].files == std::vector<std::string>({"..\\..\\3\\TRACKS\\73.OGG", "wind.wav"}) && tracks.entries[0].file_lines == std::vector<int>({8,9}) &&
          tracks.entries[1].files == std::vector<std::string>({"..\\..\\3\\TRACKS\\120.OGG"}), "a track names the game's own file; a later file is its fallback");
    std::string film;
    check(track_file("1:CAFE:EN", film) && film == "..\\TRACKS\\EN\\CAFE.OGG" &&
          track_file("1:SNOW", film) && film == "..\\TRACKS\\SNOW.OGG" &&
          track_file("1:SNOW:JA", film) && film == "..\\TRACKS\\JA\\SNOW.OGG" &&
          !track_file("1:CAFE:..", film) && !track_file("1:SNOW:EN", film), "Only installed opening track names");
    Bank badtracks;
    parse("[bed a]\ntrack = 4:1\n[bed b]\ntrack = 3:\n[bed c]\ntrack = 3:1234\n[bed d]\ntrack = 3:-1\n[bed e]\ntrack = x:2\n[bed f]\ntrack = ..\\3:1\n[space g]\nrooms = 5-3\n[space h]\nrooms = 1--2\n[space i]\nrooms = 4096\n", "badtracks.sound", badtracks);
    check(badtracks.entries.empty() && badtracks.spaces.empty() && badtracks.problems.size() == 9, "bad tracks and room ranges refused");

    Bank regions;
    { Entry a; a.bed = true; a.id = "townbed"; a.where = {"town"}; a.fade = 100; a.clips.push_back(constant(10000)); regions.entries.push_back(std::move(a)); }
    { Entry f; f.bed = true; f.id = "fieldsbed"; f.where = {"outside"}; f.fade = 100; f.clips.push_back(constant(20000)); regions.entries.push_back(std::move(f)); }
    Space town; town.id = "town"; town.rooms = {5}; Space fields; fields.id = "outside"; fields.outside = true; regions.spaces = {town, fields};
    check(fallback_space(regions, 0) == 1 && fallback_space(regions, 1) == -1, "the outdoor fallback space is found per level");
    State gs = state(regions); Mixer gm; gs.outside = true; gs.space = 0; gs.region = 0;
    check(std::abs(render(gm,gs,22050).back() - 10000) <= 1, "outdoors in the town only the town's bed plays");
    gs.outside = false; gs.space = -1;
    check(std::abs(render(gm,gs,22050).back() - 1800) <= 2, "indoors, coming from the town: its bed muffled, the fields' bed silent");
    gs.region = 1;
    check(std::abs(render(gm,gs,22050).back() - 3600) <= 2, "indoors, coming from the fields: the fields' bed muffled instead");

    const std::vector<uint8_t> ogg(kOggFixture, kOggFixture + sizeof(kOggFixture));
    Clip oc;
    const bool ogg_ok = is_ogg(ogg) && decode_ogg(ogg, oc, error);
    check(ogg_ok && oc.rate == 44100 && oc.channels == 2 && oc.frames > 20000 && oc.frames < 23000 && oc.pcm.size() == kHead * 2 &&
          oc.ogg.size() == ogg.size() && length(oc) == oc.frames, "Ogg Vorbis: rate, channels, length, a decoded head, the bytes kept");
    int whole_channels = 0, whole_rate = 0; short* whole = nullptr;
    const int whole_frames = stb_vorbis_decode_memory(kOggFixture, static_cast<int>(sizeof(kOggFixture)), &whole_channels, &whole_rate, &whole);
    check(whole && whole_frames == static_cast<int>(oc.frames) && whole_channels == 2 && std::equal(oc.pcm.begin(), oc.pcm.end(), whole), "the head is the file's first frames");
    if (ogg_ok && whole && whole_frames > 0) {
        // Three times round the loop: the head, the stream after it, the seam's 10 ms crossfade into the head, and the
        // seek back after each wrap must all give the samples of the file decoded whole.
        Bank ob; Entry oe; oe.bed = true; oe.id = "track"; oe.where = {"everywhere"}; oe.fade = 10;
        oe.clips.push_back(std::move(oc)); ob.entries.push_back(std::move(oe));
        State ogs = state(ob); Mixer omx;
        const size_t n = static_cast<size_t>(whole_frames), total = n * 3 + 1000;
        const auto out = render(omx, ogs, total);
        const double cross = 441;   // 10 ms at 44100 Hz
        int worst = 0; double pos = 0;
        for (size_t f = 0; f < total; ++f) {
            for (int ch = 0; ch < 2 && f >= 4410; ++ch) {
                const size_t i = static_cast<size_t>(pos);
                double want = whole[i * 2 + ch];
                if (pos >= n - cross) { const double t = pos - (n - cross); const size_t k = static_cast<size_t>(t); want = want * (1 - t / cross) + whole[k * 2 + ch] * (t / cross); }
                worst = (std::max)(worst, std::abs(static_cast<int>(out[f * 2 + ch]) - static_cast<int>(want)));
            }
            pos += 1; if (pos >= n) pos = cross + (pos - n);
        }
        printf("ogg stream: %zu frames, worst difference %d over three loops\n", n, worst);
        check(worst <= 2, "a streamed Ogg bed plays the file's samples through head, stream, seam and seek");
    }
    free(whole);
    std::vector<uint8_t> cut(kOggFixture, kOggFixture + 200);
    check(!decode_ogg(cut, oc, error) && !error.empty() && oc.ogg.empty() && oc.pcm.empty(), "a truncated Ogg file is refused with a reason");
    check(!decode_ogg({'O','g','g','S',0,2,0,0}, oc, error) && !is_ogg({'R','I','F','F'}), "Ogg junk refused; a WAV is not taken for Ogg");

    {
        Bank quiet;
        State rain=state(quiet);
        Mixer mixer;
        check(!peak(render(mixer,rain,4410)),"no rain in a clear sky");
        rain.rain=1;
        const int open=peak(render(mixer,rain,44100));
        rain.underCover=true;
        render(mixer,rain,14000);
        const int inside=peak(render(mixer,rain,44100));
        check(open>900 && open<6000 && inside>0 && inside<open/2,"rain under a roof is muffled");
        rain.beds=0;
        render(mixer,rain,14000);
        check(!peak(render(mixer,rain,1024)), "rain follows ambience volume");
        rain.level=1; rain.beds=1;
        check(!peak(render(mixer,rain,44100)),"no rain in the campaign");
    }
    {
        Bank quiet;
        State car = state(quiet);
        car.engine.on = true;
        car.engine.load = 1;
        car.engine.rpm = 3100;
        car.engine.speed = 130;
        Mixer taxi, bus;
        car.engine.car_model = 137;
        const auto taxiSound = render(taxi,car,11025);
        car.engine.car_model = 138;
        const auto busSound = render(bus,car,11025);
        check(peak(taxiSound)>100 && peak(busSound)>100 && taxiSound!=busSound, "legacy street taxi and bus have distinct engines");
        car.engine = {};
        render(bus,car,44100);
        check(!peak(render(bus,car,1024)), "street engine and tyres sleep after exiting");
    }
    {
        namespace sc = trmod::score;
        sc::Director director;
        sc::Context w;
        w.room=7; w.x=36; w.z=51;
        constexpr unsigned all = (1u<<sc::Count)-2;
        check(director.update(w,1,all)==sc::Manor,"music starts in the study");
        w.cinematic=true;
        check(director.update(w,2,all)==sc::Quiet,"ring has space");
        w.scene=sc::Phone;
        check(director.update(w,3,all)==sc::Phone,"phone starts immediately");
        w.scene=sc::Cheque;
        check(director.update(w,4,all)==sc::Cheque,"cafe score follows the scene");
        check(director.update(w,5,1u<<sc::City)==sc::Quiet,"absent story recording leaves original cue alone");
        w={}; w.room=253; w.x=24; w.z=788;
        check(director.update(w,6,all)==sc::Market,"on foot by Kingsmere's market cross");
        w.x=90; w.z=820;
        check(sc::Director{}.choose(w,6)==sc::Quiet,"elsewhere on foot the town has its own sounds");
        w.driving=true; w.speed=82;
        check(director.update(w,7,all)==sc::Market && director.update(w,67,all)==sc::City,"stable driving switches music");
        w.nightRain=true;
        check(director.update(w,68,all)==sc::City && director.update(w,128,all)==sc::Rain,"wet night streets");
        w.threatened=true;
        check(director.update(w,129,all)==sc::Escape,"danger interrupts travel");
        w.threatened=false; w.speed=155;
        check(director.update(w,130,all)==sc::Escape && director.update(w,155,all)==sc::Chase,"sustained fast getaway");
        w.room=188; w.z=311;
        check(director.update(w,563,all)==sc::Chase && director.update(w,625,all)==sc::A37,"return to road after danger");
        w.nightRain=false; w.room=123; w.x=89; w.z=85;
        check(director.choose(w,626)==sc::Fields,"rural acceleration");
        w.room=89;
        check(director.choose(w,627)==sc::Coast,"cove");
        w.room=105;
        check(director.choose(w,628)==sc::Pass,"mountain entrance");
        Bank music;
        parse("[bed day]\nscore = manor\nfile = one.ogg\nfade = 500\n[bed drive]\nscore = city\nfile = two.ogg\nfade = 500\n","score.sound",music);
        check(music.problems.empty() && music.entries.size()==2 && music.entries[0].music,"score entries select music bus");
        if(music.entries.size()==2) {
            music.entries[0].clips.push_back(constant(8000));
            music.entries[1].clips.push_back(constant(-8000));
            State s1=state(music);
            s1.cue=sc::Manor; s1.beds=0; s1.sfx=0;
            Mixer mx;
            check(render(mx,s1,44100).back()>7900 && mx.take_music_starts()==2,"music independent of wind volume");
            s1.cue=sc::City;
            auto cross=render(mx,s1,44100);
            check(cross.front()>7900 && cross.back()<-7900 && jump(cross)<10,"crossfade without clicks");
            mx.take_music_starts();
            s1.carRadio=true;
            auto off=render(mx,s1,6000);
            check(off.front()<-7900 && off.back()==0 && jump(off)<10 && !peak(render(mx,s1,4096)),"car radio silences score smoothly");
            s1.carRadio=false;
            auto back=render(mx,s1,21000);
            check(back.front()==0 && back.back()<-7900 && jump(back)<10 && !mx.take_music_starts(),"radio off restores score without a restart");
            s1.dialogue=true;
            const int duck=render(mx,s1,44100).back();
            check(duck<-4000 && duck>-4250,"conversation lowers the music");
            s1.music=0;
            check(peak(render(mx,s1,44100))>0 && peak(render(mx,s1,4096))==0,"music slider mutes the score");
        }
        {
            Bank amb=bed(constant(2300));
            amb.entries.front().music=true;   // wind and water can share the music volume slider
            State radio=state(amb);
            radio.carRadio=true;
            Mixer mx;
            check(render(mx,radio,44100).back()>2200,"car radio leaves unscored music-bus ambience audible");
            amb.entries.front().music=false;
            check(render(mx,radio,4096).back()>2200,"car radio leaves effects audible");
        }
        Bank invalid;
        parse("[bed wrong]\nscore=bad\nfile=a.ogg\n[level]\nlevel=1\n[bed other]\nscore=city\nfile=a.ogg\n","bad.sound",invalid);
        check(invalid.entries.empty() && invalid.problems.size()==2,"Home-only score names");
    }
    failures += sound_runtime_tests();
    printf(failures ? "RESULT: FAIL (%d)\n" : "RESULT: ALL PASS\n", failures);
    return failures ? 1 : 0;
}

namespace trmod {
namespace door { void mix(short*, int) {} }
namespace seavoice { void render(short*, int) {} }
namespace city { void gun_mix(short*, size_t, bool) {} }
}
