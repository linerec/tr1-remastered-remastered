// White-box host fixture: exercise private hooks without a game or an audio device.
#include "../src/sound.cpp"
#include "sound_ogg_fixture.h"
#include <cstdarg>

namespace trmod {
uint8_t* g_base = nullptr;
score::Context score::world() { return {}; }
Mod rock_mod{};  // Home rain follows the HD weather setting.
void log(const char*, ...) {}
int cfg_int(const wchar_t*, const wchar_t*, int value) { return value; }
void cfg_str(const wchar_t*, const wchar_t*, const wchar_t* value, wchar_t* out, int count) { wcscpy_s(out, count, value); }
const wchar_t* module_dir() { return L"."; }
bool demo_running() { return false; }
bool cfg_testing() { return false; }
void bike_level_end() {}
namespace city { void mix(int16_t*, size_t, bool) {} void taped(const int16_t*, size_t) {} bool ears_own() { return false; } }   // city_ears.cpp has a game to listen to
bool map_is_open() { return false; }
bool menu_is_open() { return false; }
int spoken = 0, hushed = 0;                                 // what of a story's words (speech.cpp has a file and a thread of its own) went by here
namespace speech {
void render(int16_t*, int) { ++spoken; }
void quiet() { ++hushed; }
void tick(bool, float) {}
void ears(const float*, float, float) {}
float speaking() { return 0; }
}
namespace filmsound { void render(int16_t*, int) {} void open(const wchar_t*, const wchar_t*) {} }
bool install_entry_hook(uint8_t*, const uint8_t*, size_t, size_t, void*, void**) { return false; }
}

namespace {
int failures = 0, types = 0, last_type = -1, last_amount = -1, writes = 0;
void check(bool ok, const char* name) { printf("[%s] %s\n", ok ? "PASS" : "FAIL", name); if (!ok) ++failures; }
void type(int t) { ++types; last_type = t; }
void amount(int a) { last_amount = a; }
MMRESULT WINAPI write(HWAVEOUT, LPWAVEHDR, UINT) { ++writes; return MMSYSERR_NOERROR; }
MMRESULT WINAPI open(LPHWAVEOUT result, UINT, LPCWAVEFORMATEX, DWORD_PTR, DWORD_PTR, DWORD) {
    if (result) *result = reinterpret_cast<HWAVEOUT>(uintptr_t(1));
    return MMSYSERR_NOERROR;
}
MMRESULT WINAPI close(HWAVEOUT) { return MMSYSERR_NOERROR; }
int level(int) { trmod::g_type = 5; return 42; }
}

int sound_runtime_tests() {
    using namespace trmod;
    using namespace trmod::sound;
    g_base = static_cast<uint8_t*>(VirtualAlloc(nullptr, 6 * 1024 * 1024, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE));
    check(g_base != nullptr, "allocate fake game"); if (!g_base) return failures;
    uint8_t host[0x1000] = {}, room_data[3 * tr1::ROOM_SIZE] = {};
    at<uint8_t*>(g_base, tr1::RVA_IFACE_PTR) = host;
    at<ReverbFn>(host, 0x290) = type; at<ReverbFn>(host, 0x288) = amount;
    at<int16_t>(g_base, tr1::RVA_CAMERA_ROOM) = 0;
    g_rooms = room_data; g_indoors = {0,1,1}; g_level = 0; g_session = true; g_state.active = true;
    g_bank.reset(new Bank()); g_state.bank = g_bank.get(); g_generation = g_bank_generation = 1;
    g_reverb = 1; g_type = 3;
    reverb_hook(2);
    check(types == 0 && last_amount == 2, "home mode without spaces preserves original type and amount");
    Space church; church.id = "church"; church.rooms = {0}; church.type = 5; church.amount = 3; g_bank->spaces.push_back(church);
    g_place_hold = Hold(); reverb_hook(2); reverb_hook(1);
    check(types == 1 && last_type == 5 && last_amount == 3, "explicit space beats outdoor classification; type only set when changed");
    g_reverb = 0; reverb_hook(2);
    check(last_type == 3 && last_amount == 2, "reverb off restores Studio B and stock amount");
    g_reverb = 2; g_bank->spaces.clear(); g_place_hold = Hold(); reverb_hook(2);
    check(last_type == 0 && last_amount == 0, "all mode dries unclaimed outdoors");
    at<int16_t>(g_base, tr1::RVA_CAMERA_ROOM) = 1; g_out_hold = Hold(); reverb_hook(1);
    check(last_type == 3 && last_amount == 1, "indoors restores Studio B and the engine amount");
    g_reverb = 1; g_bank->spaces.push_back(church); at<int16_t>(g_base, tr1::RVA_CAMERA_ROOM) = 0;
    g_place_hold = Hold(); g_out_hold = Hold(); reverb_hook(2); g_enabled.store(false); reverb_hook(2);
    check(last_type == 3 && last_amount == 2, "disabled mod forwards stock acoustics");
    g_enabled.store(true); g_type = 5; g_level_orig = level;
    check(level_hook(0) == 42 && !g_in_level.load() && !g_session && last_type == 3 && !g_state.active, "level exit stops sounds and restores type 3");
    check(!hook_reverb() && g_base[0x2A15A] == 0, "reverb hook refuses unexpected bytes");
    memcpy(g_base + 0x2A15A, "\xFF\x90\x88\x02\x00\x00", 6);
    const bool patched = hook_reverb();
    check(patched && g_base[0x2A15A] == 0xE8 && g_base[0x2A15F] == 0x90, "checked reverb call patch on fake image");
    if (patched) {
        int32_t relative; memcpy(&relative, g_base + 0x2A15B, 4);
        auto* stub = g_base + 0x2A15F + relative;
        void* target = nullptr; memcpy(&target, stub + 2, 8);
        check(target == reinterpret_cast<void*>(&reverb_hook), "reverb stub targets the real callback");
        VirtualFree(stub, 0, MEM_RELEASE);
    }

    Entry shot; shot.id = "bell"; shot.clips.resize(3);
    for (Clip& c : shot.clips) c.pcm.assign(44100, 10000);
    g_bank->entries.push_back(shot); g_session = true; g_state.active = true; g_state.level = g_level = 0;
    g_audio_hook = true; g_last_variant.fill(-1); g_state.controls = {};
    int previous = -1; bool variants = true;
    for (int i = 0; i < 100; ++i) {
        variants = variants && sound::play("bell"); const int chosen = g_state.controls[0].variant;
        variants = variants && chosen >= 0 && chosen < 3 && chosen != previous; previous = chosen;
    }
    check(variants, "100 random one-shot choices never repeat the preceding variant");
    const uint32_t serial = g_state.controls[0].serial; sound::stop("bell");
    check(!g_state.controls[0].playing && g_state.controls[0].serial == serial + 1, "stop is published with a new command serial");
    check(!sound::play("missing"), "unknown one-shot refuses playback");
    g_enabled.store(false); check(!sound::play("bell"), "play refuses while mod is off"); g_enabled.store(true);

    Bank backing;
    parse("[sound score]\nfile=score.wav\nfollow=bell\nbus=music\n", "pair.sound", backing);
    check(backing.problems.empty() && backing.entries.size() == 1, "parse a music follower");
    if (!backing.entries.empty()) {
        Entry part = backing.entries.front();
        part.clips.resize(1); part.clips.front().pcm.assign(44100, 2000);
        g_bank->entries.push_back(part);
        check(!sound::play("score") && sound::play("bell") &&
              g_state.controls[1].playing && g_state.controls[0].serial == g_state.controls[1].serial &&
              g_state.controls[1].variant == 0, "music follows a lead variant with a single play command");
        Mixer mix;
        State s = g_state; s.tick = 1000;
        auto sample = [&](float sfx, float music) {
            s.music = music; s.sfx = sfx;
            std::vector<int16_t> out(10000);
            mix.render(out.data(), out.size() / 2, s, s.tick);
            return int(out.back());
        };
        check(sample(1, 1) == 12000 && sample(1, 0) == 10000 && sample(0, 1) == 2000,
              "dialogue and underscore stay on independent volume sliders");
        sound::stop("bell"); s.controls = g_state.controls;
        check(!s.controls[1].playing && sample(1, 1) == 0, "skip fades both parts");
        g_bank->entries.pop_back();
    }
    Bank bad_pair;
    parse("[bed a]\nfile=a.wav\nfollow=b\n[sound b]\nfile=b.wav\nfollow=b\n"
          "[sound c]\nfile=a.wav\nfile=b.wav\nfollow=b\n", "pair.sound", bad_pair);
    check(bad_pair.entries.empty() && bad_pair.problems.size() == 3, "reject following beds, self and variants");

    g_write.store(0); g_read.store(0); g_audio_state = State(); g_mixer.silence(nullptr);
    g_state = State(); g_state.bank = g_bank.get(); g_state.active = true; g_state.level = 0;
    g_state.tick = GetTickCount64(); g_state.controls[0] = {1,0,true}; g_in_level.store(true);
    for (int i = 0; i < 20; ++i) publish();
    check(g_write.load() == 8 && g_read.load() == 0, "full SPSC queue never overwrites unread snapshots");
    g_write_orig = write; g_open_orig = open; g_close_orig = close;
    WAVEFORMATEX fmt{}; fmt.wFormatTag = WAVE_FORMAT_PCM; fmt.nChannels = 2; fmt.nSamplesPerSec = 44100;
    fmt.wBitsPerSample = 16; fmt.nBlockAlign = 4; fmt.nAvgBytesPerSec = 176400;
    HWAVEOUT device = nullptr; open_hook(&device,0,&fmt,0,0,0);
    check(g_format.load() == 1 && g_device.load() == device, "observed PCM16 stereo 44100 open accepted");
    std::vector<int16_t> output(5880, 0); WAVEHDR header{};
    header.lpData = reinterpret_cast<LPSTR>(output.data()); header.dwBufferLength = 11760; header.dwFlags = WHDR_PREPARED;
    write_hook(device,&header,sizeof(header));
    check(writes == 1 && output.back() > 0 && g_read.load() == 8 && g_audio_bank.load() == g_bank.get(), "waveOut hook consumes snapshots, mixes and acknowledges bank without a device");
    check(spoken == 1, "and a story's words are mixed once into each buffer that is played");
    std::fill(output.begin(),output.end(), int16_t(123)); fmt.nSamplesPerSec = 48000; open_hook(&device,0,&fmt,0,0,0);
    write_hook(device,&header,sizeof(header));
    check(g_format.load() == -1 && std::all_of(output.begin(),output.end(),[](int16_t v) { return v == 123; }), "observed unsupported format never modifies host samples");
    close_hook(device); check(g_format.load() == 0 && !g_device.load(), "closed device discards observed format");
    std::vector<int16_t> output2(5880,0); WAVEHDR second = header; second.lpData = reinterpret_cast<LPSTR>(output2.data());
    g_probe_count = 0; g_probe_device = nullptr;
    write_hook(device,&header,sizeof(header)); write_hook(device,&second,sizeof(second)); write_hook(device,&header,sizeof(header));
    check(g_format.load() == 0, "late-open fallback waits for repeated alternating buffers");
    write_hook(device,&second,sizeof(second)); check(g_format.load() == 1 && g_audio_report.load() == 2, "late-open fallback accepts host's two 11760-byte buffers");
    g_in_level.store(false); std::fill(output.begin(),output.end(),int16_t(0));
    write_hook(device,&header,sizeof(header)); std::fill(output.begin(),output.end(),int16_t(0)); write_hook(device,&header,sizeof(header));
    check(output.back() == 0, "level exit silences the actual waveOut hook");

    auto* image = static_cast<uint8_t*>(VirtualAlloc(nullptr, 8192, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE));
    auto* dos = reinterpret_cast<IMAGE_DOS_HEADER*>(image); dos->e_magic = IMAGE_DOS_SIGNATURE; dos->e_lfanew = 256;
    auto* nt = reinterpret_cast<IMAGE_NT_HEADERS64*>(image+256); nt->Signature = IMAGE_NT_SIGNATURE;
    nt->OptionalHeader.Magic = IMAGE_NT_OPTIONAL_HDR64_MAGIC; nt->OptionalHeader.SizeOfImage = 8192;
    nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT] = {1024, 40};
    auto* desc = reinterpret_cast<IMAGE_IMPORT_DESCRIPTOR*>(image+1024); desc->Name = 1200; desc->OriginalFirstThunk = 1300; desc->FirstThunk = 1400;
    memcpy(image+1200,"WINMM.dll",10); *reinterpret_cast<uint64_t*>(image+1300) = 1500;
    memcpy(image+1502,"waveOutWrite",13); *reinterpret_cast<void**>(image+1400) = reinterpret_cast<void*>(&write);
    void* original = nullptr;
    check(replace_import(image,"waveOutWrite",reinterpret_cast<void*>(&write_hook),&original) && original == reinterpret_cast<void*>(&write) &&
        *reinterpret_cast<void**>(image+1400) == reinterpret_cast<void*>(&write_hook), "PE import hook resolves by name and preserves original function");
    check(!replace_import(image,"absent",reinterpret_cast<void*>(&write_hook),&original), "absent PE import is left alone");
    VirtualFree(image,0,MEM_RELEASE);

    // The file worker in a scratch game folder: a missing game track is logged and its bed plays the next file; a
    // present track is read from the game's own TRACKS folder, two levels above trr_sounds.
    wchar_t temp[MAX_PATH] = {}; GetTempPathW(MAX_PATH, temp);
    const std::wstring root = std::wstring(temp) + L"trr_sound_test_" + std::to_wstring(GetCurrentProcessId());
    const std::wstring folders[] = {root, root + L"\\1", root + L"\\1\\trr_sounds", root + L"\\2", root + L"\\2\\TRACKS"};
    for (const std::wstring& d : folders) CreateDirectoryW(d.c_str(), nullptr);
    const std::wstring files[] = {folders[2] + L"\\t.sound", folders[2] + L"\\quiet.wav", folders[4] + L"\\5.OGG"};
    auto put = [](const std::wstring& path, const void* data, size_t size) {
        HANDLE f = CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (f == INVALID_HANDLE_VALUE) return false;
        DWORD written = 0; const bool ok = WriteFile(f, data, static_cast<DWORD>(size), &written, nullptr) && written == size;
        CloseHandle(f); return ok;
    };
    const char script[] = "[bed town]\ntrack = 3:99\nfile = quiet.wav\n[bed fields]\ntrack = 2:5\nfile = quiet.wav\n";
    const uint8_t wav[] = {'R','I','F','F',44,0,0,0,'W','A','V','E','f','m','t',' ',16,0,0,0,1,0,1,0,0x44,0xAC,0,0,0x88,0x58,1,0,2,0,16,0,
                           'd','a','t','a',8,0,0,0,1,0,2,0,3,0,4,0};
    const bool written = put(files[0], script, sizeof(script) - 1) && put(files[1], wav, sizeof(wav)) && put(files[2], kOggFixture, sizeof(kOggFixture));
    auto* job = new Load(); job->dir = folders[2]; job->level = 0; job->generation = 1;
    GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS, reinterpret_cast<LPCWSTR>(&load_worker), &job->module);
    HANDLE worker = CreateThread(nullptr, 0, load_worker, job, 0, nullptr);
    const bool done = worker && WaitForSingleObject(worker, 20000) == WAIT_OBJECT_0;
    if (worker) CloseHandle(worker);
    bool fallback = false, track = false, logged = false, noted = false;
    if (done && job->bank && job->bank->entries.size() == 2) {
        const Entry& town = job->bank->entries[0]; const Entry& fields = job->bank->entries[1];
        fallback = town.clips.size() == 1 && town.clips[0].ogg.empty() && town.clips[0].pcm.size() == 4;
        track = fields.clips.size() == 1 && !fields.clips[0].ogg.empty() && fields.clips[0].channels == 2;
        for (const std::string& p : job->bank->problems) {
            logged = logged || p.find("t.sound:2: ..\\..\\3\\TRACKS\\99.OGG: cannot read") == 0;
            noted = noted || p == "t.sound:3: bed town plays its fallback quiet.wav";
        }
    }
    check(written && done && fallback && track && logged && noted, "file worker: a missing game track is logged and falls back, a present one is read from the game folder");
    if (done) delete job;
    for (const std::wstring& f : files) DeleteFileW(f.c_str());
    for (int i = 4; i >= 0; --i) RemoveDirectoryW(folders[i].c_str());

    g_mixer.silence(nullptr); g_audio_bank.store(nullptr); g_bank.reset(); g_retiring.reset(); g_rooms = nullptr;
    VirtualFree(g_base,0,MEM_RELEASE); g_base = nullptr;
    return failures;
}
