// Acoustic spaces and a small additional mixer on the host's waveOut stream.
// Game -> audio is a bounded SPSC queue. Banks stay alive until the audio thread acknowledges the next one.
#include "lamp.h"
#include "common.h"
#include "hook.h"
#include "game_tr1.h"
#include "sound.h"
#include "dagger_door.h" // DAGGER door
#include "mem_note.h"
#include "sound_mix.h"
#include "storyboard.h"
#include "home_weather.h"
#include "weather.h"
#include "home_stability.h"
#include "dialogue_pose.h"
#include "film_sound.h"
#include "sea_voice.h"
#include "speech.h"
#include "city_game.h"
#include "machine_hooks.h"
#include <mmsystem.h>
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <memory>
#include <string>
#include <vector>

namespace trmod {
namespace {
using namespace sound;
template<class T> T& at(uint8_t* p, size_t offset) { return *reinterpret_cast<T*>(p + offset); }
template<class T> T limit(T v, T lo, T hi) { return (std::min)(hi, (std::max)(lo, v)); }
using ReverbFn = void(*)(int);
using LevelFn = int(*)(int);
LevelFn g_level_orig = nullptr;
int g_type = 3, g_reverb = 1, g_level = -1, g_timer = -1, g_region = -1;
bool g_session = false, g_dead = false, g_lara_outside = false;
uint8_t *g_rooms = nullptr, *g_lara = nullptr;
std::vector<uint8_t> g_indoors;
Hold g_place_hold, g_out_hold;
uint64_t g_generation = 0, g_bank_generation = 0, g_check = 0, g_stamp = 0;
float g_beds = 1;
score::Director g_score;
State g_state;
std::unique_ptr<Bank> g_bank, g_retiring;
std::array<int, kMaxSounds> g_last_variant{};
uint32_t g_random = 0x316B745;
uint32_t g_serial = 0;   // never starts again: a voice knows a new order by a number it has not seen

// One producer (game), one consumer (waveOut). Neither waits for the other.
std::array<State, 8> g_queue;
std::atomic<unsigned> g_write{0}, g_read{0};
std::atomic<const Bank*> g_audio_bank{nullptr};
std::atomic<bool> g_enabled{true}, g_in_level{false};
Mixer g_mixer;
State g_audio_state;
void publish() {
    const unsigned w = g_write.load(std::memory_order_relaxed);
    if (w - g_read.load(std::memory_order_acquire) == g_queue.size()) return;
    g_queue[w % g_queue.size()] = g_state;
    g_write.store(w + 1, std::memory_order_release);
}

using WriteFn = MMRESULT(WINAPI*)(HWAVEOUT, LPWAVEHDR, UINT);
using OpenFn = MMRESULT(WINAPI*)(LPHWAVEOUT, UINT, LPCWAVEFORMATEX, DWORD_PTR, DWORD_PTR, DWORD);
using CloseFn = MMRESULT(WINAPI*)(HWAVEOUT);
WriteFn g_write_orig = nullptr;
OpenFn g_open_orig = nullptr;
CloseFn g_close_orig = nullptr;
std::atomic<HWAVEOUT> g_device{nullptr};
std::atomic<int> g_format{0}, g_audio_report{0}; // 0 unknown, 1 verified, -1 unsupported
bool g_audio_hook = false;
std::atomic_flag g_rendering = ATOMIC_FLAG_INIT;
HWAVEOUT g_probe_device = nullptr;
LPSTR g_probe_buffers[2] = {};
int g_probe_count = 0;

MMRESULT WINAPI open_hook(LPHWAVEOUT output, UINT id, LPCWAVEFORMATEX format, DWORD_PTR callback, DWORD_PTR instance, DWORD flags) {
    const MMRESULT result = g_open_orig(output, id, format, callback, instance, flags);
    if (result == MMSYSERR_NOERROR && !(flags & WAVE_FORMAT_QUERY) && output && format) {
        const bool ok = format->wFormatTag == WAVE_FORMAT_PCM && format->nChannels == 2 && format->nSamplesPerSec == 44100 &&
                        format->wBitsPerSample == 16 && format->nBlockAlign == 4 && format->nAvgBytesPerSec == 176400;
        g_device.store(*output, std::memory_order_release);
        g_format.store(ok ? 1 : -1, std::memory_order_release);
        g_audio_report.store(ok ? 1 : -1, std::memory_order_release);
    }
    return result;
}
MMRESULT WINAPI close_hook(HWAVEOUT device) {
    const MMRESULT result = g_close_orig(device);
    if (result == MMSYSERR_NOERROR && device == g_device.load()) { g_device.store(nullptr); g_format.store(0); }
    return result;
}
MMRESULT WINAPI write_hook(HWAVEOUT device, LPWAVEHDR header, UINT size) {
    if (header && size >= sizeof(WAVEHDR) && header->lpData && (header->dwFlags & WHDR_PREPARED) &&
        header->dwBufferLength && header->dwBufferLength % 4 == 0 && header->dwBufferLength <= 176400 &&
        !g_rendering.test_and_set(std::memory_order_acquire)) {
        int format = g_format.load(std::memory_order_acquire);
        if (format == 0) {
            // The host usually opens its device before it loads tomb1.dll. Require its exact alternating buffers.
            if (header->dwBufferLength != 0x2DF0 || g_probe_device != device) {
                g_probe_device = device; g_probe_count = 0; g_probe_buffers[0] = g_probe_buffers[1] = nullptr;
            }
            if (header->dwBufferLength == 0x2DF0) {
                const int slot = g_probe_count & 1;
                if (g_probe_buffers[slot] && g_probe_buffers[slot] != header->lpData) g_probe_count = 0;
                g_probe_buffers[g_probe_count & 1] = header->lpData;
                if (++g_probe_count >= 4 && g_probe_buffers[0] != g_probe_buffers[1]) {
                    g_device.store(device); g_format.store(1); format = 1; g_audio_report.store(2);
                }
            }
        }
        unsigned r = g_read.load(std::memory_order_relaxed);
        const unsigned w = g_write.load(std::memory_order_acquire);
        while (r != w) { g_audio_state = g_queue[r % g_queue.size()]; ++r; }
        g_read.store(r, std::memory_order_release);
        State state = g_audio_state;
        state.active = state.active && g_enabled.load(std::memory_order_relaxed) && g_in_level.load(std::memory_order_relaxed);
        if (format == 1 && device == g_device.load(std::memory_order_acquire)) {
            g_mixer.render(reinterpret_cast<int16_t*>(header->lpData), header->dwBufferLength / 4, state, GetTickCount64());
            if(boards::audio().active.load())
                boards::audio().render(reinterpret_cast<int16_t*>(header->lpData),int(header->dwBufferLength/4),
                    g_enabled.load()?g_beds:0.f);
            // The street first, then the machines: whoever shuts the door of a telephone box shuts out all that is in the buffer by then.
            city::mix(reinterpret_cast<int16_t*>(header->lpData), header->dwBufferLength / 4, state.active);
            if (g_enabled.load()) seavoice::render(reinterpret_cast<int16_t*>(header->lpData), int(header->dwBufferLength / 4));
            else seavoice::render(nullptr, 0); // JOY voice: release the whale if sound was switched off during the show
            if (lamp::link().audio && g_enabled.load()) lamp::link().audio(reinterpret_cast<int16_t*>(header->lpData), int(header->dwBufferLength / 4));
            if (hook::link().audio && g_enabled.load()) hook::link().audio(reinterpret_cast<int16_t*>(header->lpData), int(header->dwBufferLength / 4));
            if (const auto f = machines::hooks().sound.load()) f(reinterpret_cast<int16_t*>(header->lpData), int(header->dwBufferLength / 4));
            filmsound::render(reinterpret_cast<int16_t*>(header->lpData), int(header->dwBufferLength / 4));      // while a film runs it is all one hears, but for what is said
            if (state.active && g_enabled.load()) door::mix(reinterpret_cast<int16_t*>(header->lpData), int(header->dwBufferLength / 4)); // DAGGER door
            speech::render(reinterpret_cast<int16_t*>(header->lpData), int(header->dwBufferLength / 4));
            city::gun_mix(reinterpret_cast<int16_t*>(header->lpData),header->dwBufferLength/4,state.active); // BANG
            city::taped(reinterpret_cast<const int16_t*>(header->lpData), header->dwBufferLength / 4);
        } else g_mixer.silence(state.bank); // still acknowledge banks so acoustics can reload without supported audio
        g_audio_bank.store(g_mixer.bank(), std::memory_order_release);
        g_rendering.clear(std::memory_order_release);
    }
    return g_write_orig(device, header, size);
}

bool replace_import(uint8_t* image, const char* name, void* hook, void** original) {
    const auto* dos = reinterpret_cast<IMAGE_DOS_HEADER*>(image);
    if (dos->e_magic != IMAGE_DOS_SIGNATURE || dos->e_lfanew <= 0) return false;
    const auto* nt = reinterpret_cast<IMAGE_NT_HEADERS64*>(image + dos->e_lfanew);
    if (nt->Signature != IMAGE_NT_SIGNATURE || nt->OptionalHeader.Magic != IMAGE_NT_OPTIONAL_HDR64_MAGIC) return false;
    const DWORD image_size = nt->OptionalHeader.SizeOfImage;
    const auto& imports = nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT];
    if (!imports.VirtualAddress || imports.VirtualAddress >= image_size || imports.Size > image_size - imports.VirtualAddress) return false;
    auto* desc = reinterpret_cast<IMAGE_IMPORT_DESCRIPTOR*>(image + imports.VirtualAddress);
    for (size_t d = 0; d < imports.Size / sizeof(*desc) && desc[d].Name; ++d) {
        if (!desc[d].OriginalFirstThunk) continue;
        for (size_t n = 0;; ++n) {
            const uint64_t a = uint64_t(desc[d].OriginalFirstThunk) + n * sizeof(IMAGE_THUNK_DATA64);
            const uint64_t b = uint64_t(desc[d].FirstThunk) + n * sizeof(IMAGE_THUNK_DATA64);
            if (a + 8 > image_size || b + 8 > image_size) break;
            const uint64_t item = *reinterpret_cast<const uint64_t*>(image + a);
            if (!item) break;
            if (IMAGE_SNAP_BY_ORDINAL64(item) || item + 2 >= image_size) continue;
            const char* imported = reinterpret_cast<const char*>(image + item + 2);
            if (!memchr(imported, 0, image_size - static_cast<size_t>(item) - 2) || strcmp(imported, name)) continue;
            void** slot = reinterpret_cast<void**>(image + b); DWORD old;
            if (!VirtualProtect(slot, sizeof(void*), PAGE_READWRITE, &old)) return false;
            *original = *slot;
            InterlockedExchangePointer(slot, hook);
            VirtualProtect(slot, sizeof(void*), old, &old);
            return true;
        }
    }
    return false;
}

void restore_reverb() {
    auto* host = at<uint8_t*>(g_base, tr1::RVA_IFACE_PTR);
    if (host && g_type != 3) {
        if (auto fn = at<ReverbFn>(host, 0x290)) fn(3);
        g_type = 3;
    }
}
Point camera_point() {
    const auto* p = reinterpret_cast<const int32_t*>(g_base + tr1::RVA_CAMERA_POS_X);
    return {p[0] / 1024.0f, p[1] / 1024.0f, p[2] / 1024.0f};
}
bool outside_room(int room) {
    return room >= 0 && static_cast<size_t>(room) < g_indoors.size() && !g_indoors[room];
}
void listener() {
    const uint64_t now = GetTickCount64();
    const int room = at<int16_t>(g_base, tr1::RVA_CAMERA_ROOM);
    g_state.eye = camera_point();
    g_state.underCover = false;
    const bool outside = outside_room(room);
    g_state.outside = g_out_hold.update(outside ? 1 : 0, now) != 0;
    const int space = g_bank ? choose_space(*g_bank, g_level, room, g_state.eye, outside) : -1;
    g_state.space = g_place_hold.update(space, now);
    // The outdoor place the camera was last in (before any: the outdoor fallback) keeps its beds, muffled, indoors.
    if (g_state.outside && g_state.space >= 0) g_region = g_state.space;
    g_state.region = g_region >= 0 ? g_region : g_bank ? fallback_space(*g_bank, g_level) : -1;
    g_state.water = room >= 0 && static_cast<size_t>(room) < g_indoors.size() && (at<uint16_t>(g_rooms + room * tr1::ROOM_SIZE, tr1::ROOM_FLAGS) & 1);
    const auto* target = reinterpret_cast<const int32_t*>(g_base + tr1::RVA_CAMERA_TARGET_X);
    g_state.forward_x = target[0] / 1024.0f - g_state.eye.x;
    g_state.forward_z = target[2] / 1024.0f - g_state.eye.z;
}
int gun_amount=0; // BANG
void reverb_hook(int amount) {
    auto* host = at<uint8_t*>(g_base, tr1::RVA_IFACE_PTR);
    if (!host) return;
    int type = 3;
    if (!g_dead && g_session && g_enabled.load() && g_reverb && g_state.active) {
        listener();
        const bool has_spaces = g_bank && g_bank_generation == g_generation && !g_bank->spaces.empty();
        if (g_reverb == 2 || has_spaces) {
            if (g_bank && g_state.space >= 0 && static_cast<size_t>(g_state.space) < g_bank->spaces.size()) {
                type = g_bank->spaces[g_state.space].type; amount = g_bank->spaces[g_state.space].amount;
            } else if (g_state.outside) { type = 0; amount = 0; }
        }
    }
    if (g_type != type) {
        if (auto fn = at<ReverbFn>(host, 0x290)) fn(type);
        g_type = type;
        log("sound: reverb type %d amount %d (camera room %d)", type, amount, at<int16_t>(g_base, tr1::RVA_CAMERA_ROOM));
    }
    gun_amount=amount; // BANG
    if (auto fn = at<ReverbFn>(host, 0x288)) fn(amount);
}
bool hook_reverb() {
    uint8_t* site = g_base + 0x2A15A;
    static const uint8_t expected[] = {0xFF, 0x90, 0x88, 0x02, 0x00, 0x00};
    if (memcmp(site, expected, sizeof(expected))) { log("sound: reverb call bytes differ at +0x2A15A; reverb unchanged"); return false; }
    SYSTEM_INFO info; GetSystemInfo(&info);
    const uintptr_t center = reinterpret_cast<uintptr_t>(site) & ~(uintptr_t(info.dwAllocationGranularity) - 1);
    uint8_t* stub = nullptr;
    for (uintptr_t distance = info.dwAllocationGranularity; distance < 0x70000000 && !stub; distance += info.dwAllocationGranularity) {
        for (int side = 0; side < 2 && !stub; ++side) {
            const uintptr_t address = side ? center + distance : center > distance ? center - distance : 0;
            if (address) stub = static_cast<uint8_t*>(VirtualAlloc(reinterpret_cast<void*>(address), 32, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE));
        }
    }
    if (!stub) { log("sound: cannot allocate reverb trampoline"); return false; }
    // Preserve the call's return address and ABI; the stub tail-jumps to our normal C++ function.
    void* target = reinterpret_cast<void*>(&reverb_hook);
    stub[0] = 0x48; stub[1] = 0xB8; memcpy(stub + 2, &target, 8); stub[10] = 0xFF; stub[11] = 0xE0;
    DWORD old;
    if (!VirtualProtect(site, 6, PAGE_EXECUTE_READWRITE, &old)) { VirtualFree(stub, 0, MEM_RELEASE); return false; }
    const int32_t relative = static_cast<int32_t>(stub - (site + 5));
    site[0] = 0xE8; memcpy(site + 1, &relative, 4); site[5] = 0x90;
    VirtualProtect(site, 6, old, &old); FlushInstructionCache(GetCurrentProcess(), site, 6);
    log("sound: reverb call +0x2A15A hooked (room type restored at level exit)");
    return true;
}

struct File { std::wstring name; uint64_t stamp = 0; };
struct Load {
    std::wstring dir;
    int level = -1;
    uint64_t generation = 0, previous = 0, stamp = 0;
    bool changed = false;
    bool failed = false;
    HMODULE module = nullptr;
    std::unique_ptr<Bank> bank;
};
HANDLE g_worker = nullptr;
Load* g_load = nullptr; // written by worker, read only after its handle is signalled
std::wstring wide(const std::string& s) {
    const int n = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, s.data(), static_cast<int>(s.size()), nullptr, 0);
    std::wstring w(static_cast<size_t>(n), 0);
    if (n) MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, s.data(), static_cast<int>(s.size()), &w[0], n);
    return w;
}
std::string utf8(const std::wstring& s) {
    const int n = WideCharToMultiByte(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), nullptr, 0, nullptr, nullptr);
    std::string out(static_cast<size_t>(n), 0);
    if (n) WideCharToMultiByte(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), &out[0], n, nullptr, nullptr);
    return out;
}
bool read_file(const std::wstring& path, std::vector<uint8_t>& bytes, size_t maximum) {
    HANDLE f = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (f == INVALID_HANDLE_VALUE) return false;
    LARGE_INTEGER size{}; bool ok = GetFileSizeEx(f, &size) && size.QuadPart >= 0 && static_cast<uint64_t>(size.QuadPart) <= maximum;
    if (ok) {
        bytes.resize(static_cast<size_t>(size.QuadPart)); DWORD read = 0;
        ok = ReadFile(f, bytes.data(), static_cast<DWORD>(bytes.size()), &read, nullptr) && read == bytes.size();
    }
    if (!ok) log("sound: %ls refused (%lld bytes, limit %zu bytes)", path.c_str(), size.QuadPart, maximum); // JOY net
    CloseHandle(f); return ok;
}
DWORD WINAPI load_worker(void* arg) {
    Load& job = *static_cast<Load*>(arg);
    try {
        std::vector<File> files;
        WIN32_FIND_DATAW data;
        HANDLE find = FindFirstFileW((job.dir + L"\\*").c_str(), &data);
        if (find != INVALID_HANDLE_VALUE) {
            do {
                if (data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) continue;
                const wchar_t* ext = wcsrchr(data.cFileName, L'.');
                if (!ext || (_wcsicmp(ext, L".sound") && _wcsicmp(ext, L".wav") && _wcsicmp(ext,L".lip") && _wcsicmp(ext,L".ogg") && _wcsicmp(data.cFileName, L"drive.trva"))) continue;
                const uint64_t time = (uint64_t(data.ftLastWriteTime.dwHighDateTime) << 32) | data.ftLastWriteTime.dwLowDateTime;
                files.push_back({data.cFileName, time ^ (uint64_t(data.nFileSizeHigh) << 32) ^ data.nFileSizeLow});
            } while (FindNextFileW(find, &data));
            FindClose(find);
        }
        std::sort(files.begin(), files.end(), [](const File& a, const File& b) { return a.name < b.name; });
        job.stamp = 1469598103934665603ull;
        for (const File& f : files) { for (wchar_t c : f.name) job.stamp = (job.stamp ^ c) * 1099511628211ull; job.stamp = (job.stamp ^ f.stamp) * 1099511628211ull; }
        job.changed = job.stamp != job.previous;
        if (job.changed) {
            job.bank.reset(new Bank());
            for (const File& f : files) {
                const wchar_t* ext = wcsrchr(f.name.c_str(), L'.');
                if (_wcsicmp(ext, L".sound")) continue;
                std::vector<uint8_t> bytes;
                if (!read_file(job.dir + L"\\" + f.name, bytes, 1024 * 1024)) {
                    job.bank->problems.push_back(utf8(f.name) + ":1: cannot read .sound file (limit 1 MiB)"); continue;
                }
                parse(std::string(bytes.begin(), bytes.end()), utf8(f.name), *job.bank);
            }
            auto& entries = job.bank->entries; auto& spaces = job.bank->spaces;
            entries.erase(std::remove_if(entries.begin(), entries.end(), [&](const Entry& e) { return e.level != job.level; }), entries.end());
            spaces.erase(std::remove_if(spaces.begin(), spaces.end(), [&](const Space& s) { return s.level != job.level; }), spaces.end());
            size_t memory = 0;
            if (job.level == 0 && std::any_of(files.begin(), files.end(), [](const File& f) {
                    return !_wcsicmp(f.name.c_str(), L"drive.trva");
                })) {
                std::vector<uint8_t> bytes;
                if (read_file(job.dir + L"\\drive.trva", bytes, 16 * 1024 * 1024) && job.bank->drive.decode(bytes))
                    memory = bytes.size();
                else job.bank->problems.push_back("drive.trva invalid, using procedural vehicles");
            }
            for (Entry& e : entries) {
                if (!e.follow.empty() && std::none_of(entries.begin(), entries.end(), [&](const Entry& other) {
                    return !other.bed && other.follow.empty() && other.id == e.follow;
                })) job.bank->problems.push_back(e.source + ":" + std::to_string(e.line) + ": unknown or nested follow target " + e.follow);
                for (const std::string& w : e.where) {
                    if (w != "everywhere" && w != "outdoors" && w != "indoors" &&
                        std::none_of(spaces.begin(), spaces.end(), [&](const Space& s) { return s.id == w; }))
                        job.bank->problems.push_back(e.source + ":" + std::to_string(e.line) + ": unknown space " + w);
                }
                for (size_t i = 0; i < e.files.size(); ++i) {
                    if (e.bed && !e.clips.empty()) break;   // a bed plays its first usable file; the rest are fallbacks
                    std::vector<uint8_t> bytes; Clip clip; std::string error;
                    const std::wstring filename = wide(e.files[i]);
                    // `track =` names a file in the game's own TRACKS folders (..\..\N\TRACKS\*.OGG), read where it is.
                    if (filename.empty() || !read_file(job.dir + L"\\" + filename, bytes, 64 * 1024 * 1024)) error = "cannot read the file (missing, or over 64 MiB)";
                    else if (is_ogg(bytes) ? decode_ogg(std::move(bytes), clip, error) : decode_wav(bytes, clip, error)) {
                        if (clip.ogg.empty() && !e.bed && !e.music && e.follow.empty()) {
                            std::vector<uint8_t> lipdata;
                            if(read_file(job.dir+L"\\"+filename+L".lip",lipdata,8+4096*12)){
                                if(!lip::decode(lipdata,bytes,int(length(clip)*1000/clip.rate),clip.phones))
                                    log("sound: %s stale or invalid lip timing, using envelope",e.id.c_str());
                                else if(cfg_testing())log("sound: %s aligned %zu phones",e.id.c_str(),clip.phones.size());
                            }
                        }
                        const size_t size = clip.pcm.size() * 2 + clip.ogg.size()+clip.phones.size()*sizeof(lip::Cue);
                        if (memory + size > 256 * 1024 * 1024) error = "decoded bank exceeds 256 MiB";
                        else {
                            memory += size; e.clips.push_back(std::move(clip));
                            if (e.bed && i > 0) job.bank->problems.push_back(e.source + ":" + std::to_string(e.file_lines[i]) + ": bed " + e.id + " plays its fallback " + e.files[i]);
                        }
                    }
                    if (e.cue != score::Quiet && !e.clips.empty()) job.bank->scoreMask |= 1u << e.cue;
                    if (!error.empty()) job.bank->problems.push_back(e.source + ":" + std::to_string(e.file_lines[i]) + ": " + e.files[i] + ": " + error);
                }
            }
        }
    } catch (...) {
        job.changed = false; job.failed = true; // retain the last complete bank; retry after the next interval
    }
    const HMODULE module = job.module;
    FreeLibraryAndExitThread(module, 0);
}
void service_files(uint64_t now) {
    if (g_retiring && (!g_audio_hook || g_audio_bank.load(std::memory_order_acquire) == g_bank.get())) g_retiring.reset();
    if (g_worker && WaitForSingleObject(g_worker, 0) == WAIT_OBJECT_0 && !g_retiring) {
        CloseHandle(g_worker); g_worker = nullptr;
        std::unique_ptr<Load> job(g_load); g_load = nullptr;
        if (job->failed) log("sound: trr_sounds:0: file worker failed; keeping the previous bank and retrying");
        if (job->generation == g_generation && job->changed && job->bank) {
            g_stamp = job->stamp;
            for (const auto& problem : job->bank->problems) log("sound: %s", problem.c_str());
            g_retiring = std::move(g_bank); g_bank = std::move(job->bank);
            g_bank_generation = g_generation;
            // A space with walls whose rooms all lie under the open sky belongs to a level that is gone: the inn's bar is a meadow now.
            auto& known = g_bank->spaces;
            known.erase(std::remove_if(known.begin(), known.end(), [](const Space& s) {
                const bool gone = !s.rooms.empty() && !s.area && s.type && std::all_of(s.rooms.begin(), s.rooms.end(), [](int r) { return outside_room(r); });
                if (gone) log("sound: space %s is out of doors in this level; ignored, and its beds with it", s.id.c_str());
                return gone;
            }), known.end());
            g_state.controls = {}; g_last_variant.fill(-1); g_place_hold = Hold(); g_region = -1;
            if (g_bank->scoreMask) log("sound: Home score mask %X", g_bank->scoreMask);
            if (g_bank->drive.ready()) log("sound: drive.trva loaded (7 vehicles, 17 effects)");
            log("sound: level %d loaded: %zu spaces, %zu sounds", g_level, g_bank->spaces.size(), g_bank->entries.size());
            mem_note("the sounds");
        }
    }
    if (!g_worker && !g_retiring && now >= g_check) {
        g_check = now + 1000;
        std::unique_ptr<Load> job(new Load());
        job->dir = std::wstring(module_dir()) + L"\\trr_sounds";
        job->level = g_level; job->generation = g_generation; job->previous = g_stamp;
        if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS, reinterpret_cast<LPCWSTR>(&load_worker), &job->module)) return;
        g_load = job.release();
        g_worker = CreateThread(nullptr, 0, load_worker, g_load, 0, nullptr);
        if (!g_worker) { FreeLibrary(g_load->module); delete g_load; g_load = nullptr; log("sound: cannot start file worker"); }
    }
}
void classify_rooms() {
    const int count = at<int16_t>(g_base, tr1::RVA_ROOM_COUNT);
    if (!g_rooms || count <= 0 || count > tr1::MAX_ROOMS_SANITY) { g_indoors.clear(); return; }
    std::vector<Room> rooms(static_cast<size_t>(count));
    for (int i = 0; i < count; ++i) {
        auto* r = g_rooms + i * tr1::ROOM_SIZE;
        rooms[i].flags = at<uint16_t>(r, tr1::ROOM_FLAGS);
        const int nx = at<int16_t>(r, tr1::ROOM_NX), nz = at<int16_t>(r, tr1::ROOM_NZ);
        auto* sectors = at<uint8_t*>(r, tr1::ROOM_SECTORS);
        if (!sectors || nx <= 0 || nz <= 0 || nx > 256 || nz > 256) continue;
        for (int j = 0; j < nx * nz; ++j) {
            auto* s = sectors + j * tr1::SECTOR_STRIDE;
            rooms[i].sectors.push_back({at<int8_t>(s, tr1::SECTOR_FLOOR), at<uint8_t>(s, tr1::SECTOR_SKY)});
        }
    }
    g_indoors = classify(rooms);
    log("sound: level %d classified: %zu rooms, %zu outdoors (level-start portals)", g_level, g_indoors.size(),
        static_cast<size_t>(std::count(g_indoors.begin(), g_indoors.end(), uint8_t(0))));
}
// Somebody speaks: a spoken take is one with lip timing, or a long one on the effects bus of a scene.
float words_now() {
    float says = 0;
    if (g_bank && g_audio_hook) for (size_t i = 0; i < g_bank->entries.size(); ++i) {
        const Entry& e = g_bank->entries[i];
        const Control& c = g_state.controls[i];
        if (!c.playing || e.bed || e.music || !e.follow.empty() || c.variant < 0 || size_t(c.variant) >= e.clips.size()) continue;
        const Clip& clip = e.clips[size_t(c.variant)];
        if (clip.phones.empty() && !(g_state.dialogue && length(clip) > size_t(clip.rate))) continue;
        const int ms = g_mixer.cursor(i, c.serial);
        if (ms >= 0) says = 1;
    }
    return (std::max)(says, g_state.dialogue ? .35f : 0.f);
}
void tick() {
    const uint64_t now = GetTickCount64();
    g_enabled.store(sound_mod.on);
    if (!g_session || !tr1::lara_item()) { g_state.active = false; g_lara_outside = false; restore_reverb(); publish(); return; }
    auto* host = at<uint8_t*>(g_base, tr1::RVA_IFACE_PTR);
    const auto get_game = host ? at<int(*)()>(host, 0x18) : nullptr;
    if (!get_game || get_game() != 0 || demo_running()) { g_state.active = false; g_lara_outside = false; restore_reverb(); publish(); return; }
    const int level = at<int>(g_base, tr1::RVA_LEVEL_NUMBER), timer = at<int>(g_base, tr1::RVA_LEVEL_TIMER);
    if (level != g_level || tr1::rooms() != g_rooms || tr1::lara_item() != g_lara || timer < g_timer) {
        restore_reverb(); g_level = level; g_rooms = tr1::rooms(); g_lara = tr1::lara_item();
        g_score = {}; g_state.cue = score::Quiet;
        speech::quiet();
        ++g_generation; g_stamp = 0; g_check = 0; g_place_hold = Hold(); g_out_hold = Hold(); g_region = -1;
        for (Control& c : g_state.controls) { c.serial = ++g_serial; c.playing = false; }
        classify_rooms();
    }
    g_timer = timer;
    service_files(now);
    g_lara_outside = outside_room(at<int16_t>(g_lara, tr1::ITEM_ROOM));
    g_state.bank = g_bank.get(); g_state.tick = now; g_state.level = level;
    g_state.active = sound_mod.on; g_state.beds = g_beds;
    const bool hd=stable::home_hd().resolve(level==0,(host[tr1::IFACE_FLAGS]&tr1::IFACE_NEW_GFX)!=0);
    g_state.rain=level==0 && rock_mod.on && hd ?
        weather::effective(daylight::clock_ticks().load()).rate : 0.f;
    g_state.sfx = limit(at<int16_t>(host, 0x85C), int16_t(0), int16_t(10)) / 10.0f;
    g_state.carRadio = level == 0 && machines::hooks().carRadio.load();
    g_state.music = limit(at<int16_t>(host, 0x85E), int16_t(0), int16_t(10)) / 10.0f;
    if (level == 0 && g_bank && g_bank_generation == g_generation && g_bank->scoreMask) {
        auto w = score::world();
        w.room = at<int16_t>(g_lara, tr1::ITEM_ROOM);
        w.x = at<int32_t>(g_lara, tr1::ITEM_POS_X) / 1024.f;
        w.z = at<int32_t>(g_lara, tr1::ITEM_POS_Z) / 1024.f;
        const int ticks = daylight::clock_ticks().load();
        w.nightRain = daylight::sample(weather::light_ticks(ticks)).night > .5f &&
                      weather::effective(ticks).rate > .15f;
        const auto next = g_score.update(w, timer, g_bank->scoreMask);
        if (cfg_testing() && next != g_state.cue)
            log("sound: score %s room=%d speed=%.1f", score::name(next), w.room, w.speed);
        g_state.cue = next;
        g_state.dialogue = w.dialogue;
    } else {
        g_state.cue = score::Quiet;
        g_state.dialogue = level == 0 && score::world().dialogue;
    }
    g_state.own = city::ears_own();
    {                                                      // what a story says (speech.h): it stands still under a menu, and all else steps back
        const float ear[3] = {g_state.eye.x * 1024, g_state.eye.y * 1024, g_state.eye.z * 1024};
        speech::ears(ear, g_state.forward_x, g_state.forward_z);
        speech::tick(menu_is_open() || map_is_open(), g_state.active ? g_state.sfx : 0.f);
    }
    g_state.speech = (std::max)(words_now(), speech::speaking());
    listener(); publish();
    if (cfg_testing()) {
        const unsigned music = g_mixer.take_music_starts();
        if (music) log("sound: score playing %X", music);
        const auto clips = g_mixer.take_drive_starts();
        if (clips) log("sound: drive clips %llX", static_cast<unsigned long long>(clips));
    }
    const int report = g_audio_report.exchange(0);
    if (report) log("sound: waveOut format %s", report == 1 ? "verified: PCM16 stereo 44100 Hz" : report == 2 ? "inferred: two alternating 11760-byte buffers (PCM16 stereo 44100 Hz)" : "unsupported; custom mixer disabled");
}
void pre() {
    if (g_dead) return;
    __try { shortage::spare(shortage::Tick, tick); }
    __except (EXCEPTION_EXECUTE_HANDLER) {
        g_dead = true; g_lara_outside = false; g_enabled.store(false);
        log("sound: game memory read failed; custom sound disabled for this run");
    }
}
void post() {
    if (g_dead || !g_state.active) return;
    __try { shortage::spare(shortage::Tick, [] { listener(); g_state.tick = GetTickCount64(); publish(); }); }
    __except (EXCEPTION_EXECUTE_HANDLER) { g_dead = true; g_enabled.store(false); log("sound: camera read failed; custom sound disabled"); }
}
void sound_level_enter(int demo) {
    g_level = -1; g_timer = -1; g_lara_outside = false;
    g_session = demo == 0; g_in_level.store(g_session);
}
void sound_level_exit() {
    bike_level_end();
    g_state.engine = EngineSound();
    g_session = false; g_in_level.store(false); g_lara_outside = false;
    g_state.active = false; publish(); restore_reverb();
    log("sound: level ended; beds stopped, reverb type 3 restored");
}
void sound_lifecycle_cb(int demo, bool exiting) {
    if (!exiting) sound_level_enter(demo);
    else sound_level_exit();
}
int level_hook(int demo) {
    sound_level_enter(demo);
    const int result = g_level_orig(demo);
    sound_level_exit();
    return result;
}
void toggle(bool on) { g_enabled.store(on); }
bool init() {
    if (!cfg_int(L"sound", L"enabled", 1)) { log("sound: disabled in config"); return false; }
    sound_mod.on = cfg_int(L"sound", L"default_on", 1) != 0;
    g_enabled.store(sound_mod.on);
    g_beds = limit(cfg_int(L"sound", L"volume", 100), 0, 100) / 100.0f;
    wchar_t mode[16]; cfg_str(L"sound", L"reverb", L"home", mode, 16);
    g_reverb = !_wcsicmp(mode, L"off") ? 0 : !_wcsicmp(mode, L"all") ? 2 : 1;
    if (!level_lifecycle_install()) {
        log("sound: level loop hook refused; sound disabled"); return false;
    }
    level_lifecycle_register(&sound_lifecycle_cb);
    g_level_orig = level_lifecycle().orig;
    if (!hook_reverb()) g_reverb = 0;
    filmsound::open((std::wstring(module_dir()) + L"\\trr_films\\sounds").c_str(), (std::wstring(module_dir()) + L"\\SFX\\MAIN.SFX").c_str());
    auto* host = reinterpret_cast<uint8_t*>(GetModuleHandleW(nullptr));
    // The host's import table outlives a FreeLibrary of this DLL: keep the DLL mapped for as long as the process runs.
    HMODULE pinned = nullptr;
    g_audio_hook = GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_PIN,
                                      reinterpret_cast<LPCWSTR>(&write_hook), &pinned) &&
                   replace_import(host, "waveOutWrite", reinterpret_cast<void*>(&write_hook), reinterpret_cast<void**>(&g_write_orig));
    if (g_audio_hook) {
        replace_import(host, "waveOutOpen", reinterpret_cast<void*>(&open_hook), reinterpret_cast<void**>(&g_open_orig));
        replace_import(host, "waveOutClose", reinterpret_cast<void*>(&close_hook), reinterpret_cast<void**>(&g_close_orig));
    }
    log("sound: waveOutWrite %s; reverb=%ls, beds=%d%%", g_audio_hook ? "import hooked" : "import absent; acoustics only", mode, static_cast<int>(g_beds * 100));
    return true;
}
}

namespace sound {
// BANG. Use the active space or the engine's own room amount.
float gun_decay() {
    if (!g_state.active || g_state.outside) return 0;
    if (g_bank && size_t(g_state.space)<g_bank->spaces.size()) {
        const auto& r=g_bank->spaces[g_state.space];
        constexpr float seconds[]={0,.48f,.67f,.87f,1.33f,1.95f,3.55f};
        return seconds[limit(r.type,0,6)]*(.8f+.1f*r.amount);
    }
    return g_level==1?3.4f:.72f+.63f*limit(gun_amount,0,4);
}
bool outdoors() { return !g_dead && g_session && g_lara_outside; }
bool open_air() { return g_dead || !g_session || !g_state.active || g_state.outside; }
bool drowned() { return !g_dead && g_session && g_state.active && g_state.water; }
float speaking() { return g_dead || !g_session || !g_state.active ? 0.f : g_state.speech; }
// Publish a line and its optional music together. Followers are single takes with their own bus.
// Their controls have the same start and stop commands, but never drive subtitle timing.
static void command(size_t index, int variant, bool playing, float gain = 1) {
    const Entry& lead = g_bank->entries[index];
    const uint32_t serial = ++g_serial;
    g_state.controls[index] = {serial, variant, playing, gain};
    for (size_t i = 0; i < g_bank->entries.size(); ++i) {
        const Entry& part = g_bank->entries[i];
        if (part.level != lead.level || part.follow != lead.id || part.clips.empty()) continue;
        g_state.controls[i] = {serial, 0, playing};
    }
    publish();
}
bool play(const char* id, float gain) {
    if (!id || !g_bank || !g_session || !g_state.active || !g_enabled.load() || !g_audio_hook) return false;
    for (size_t i = 0; i < g_bank->entries.size(); ++i) {
        const Entry& e = g_bank->entries[i];
        if (e.bed || !e.follow.empty() || e.level != g_level || _stricmp(e.id.c_str(), id) != 0 || e.clips.empty()) continue;
        g_random ^= g_random << 13; g_random ^= g_random >> 17; g_random ^= g_random << 5;
        int variant = 0; const int n = static_cast<int>(e.clips.size());
        if (n > 1) { variant = static_cast<int>(g_random % (n - 1)); if (variant >= g_last_variant[i]) ++variant; if (g_last_variant[i] < 0) variant = static_cast<int>(g_random % n); }
        g_last_variant[i] = variant;
        command(i, variant, true, gain);
        return true;
    }
    log("sound: quest:0: cannot play '%s' in level %d (missing sound or WAV)", id, g_level);
    return false;
}
void engine(const EngineSound& e, float x, float y, float z) { g_state.engine = e; g_state.engine_at = {x, y, z}; }
int cursor(const char* id, unsigned& serial) {
    if (!id || !g_session || !g_bank || !g_enabled.load() || g_format.load() != 1) return -1;
    for (size_t i = 0; i < g_bank->entries.size(); ++i) {
        const Entry& e = g_bank->entries[i];
        if (e.bed || e.level != g_level || _stricmp(e.id.c_str(), id) != 0) continue;
        const auto& c = g_state.controls[i];
        if (!c.playing || (serial && serial != c.serial)) return -1;
        serial = c.serial;
        return g_mixer.cursor(i, serial);
    }
    return -1;
}
int speech_lead(const char* id) {
    if(!g_session || !g_bank || !g_enabled.load() || !g_audio_hook)return 0;
    for(const auto& e:g_bank->entries)
        if(e.level==g_level && !e.bed && e.follow.empty() && e.clips.size()==1 &&
           !_stricmp(e.id.c_str(),id))return lip::lead(e.clips.front().phones);
    return 0;
}
void speech(unsigned serial, int ms, acting::Pose& pose) {
    if (!serial || !g_session || !g_bank || ms<0) return;
    for (size_t i=0;i<g_bank->entries.size();++i) {
        const auto& e=g_bank->entries[i];
        const auto& c=g_state.controls[i];
        if (c.serial!=serial || !c.playing || !e.follow.empty() || e.bed || e.level!=g_level ||
            c.variant<0 || size_t(c.variant)>=e.clips.size()) continue;
        const auto& clip=e.clips[c.variant];
        if (clip.ogg.empty()){
            acting::speech(pose,clip.pcm.data(),length(clip),clip.channels,clip.rate,ms);
            if (!clip.phones.empty()) {
                const auto shape=lip::sample(clip.phones,ms);
                const float level=.58f+.42f*acting::unit(2.6f*pose.jaw+pose.wide);
                pose.jaw=shape.jaw*level; pose.round=shape.round*level;
                pose.wide=shape.wide*level; pose.bite=shape.bite;
            }
        }
        return;
    }
}
void stop(const char* id) {
    if (!id || !g_bank) return;
    for (size_t i = 0; i < g_bank->entries.size(); ++i) if (!g_bank->entries[i].bed && _stricmp(g_bank->entries[i].id.c_str(), id) == 0) {
        if (g_bank->entries[i].follow.empty()) command(i, -1, false);
    }
}
}
Mod sound_mod = {"sound", "Sound", init, pre, post, toggle, true, false};
float sound_volume(bool music) {
    const auto* const host = g_base ? *reinterpret_cast<uint8_t* const*>(g_base + tr1::RVA_IFACE_PTR) : nullptr;
    if (!host) return 1.f;
    return (std::min)(10, (std::max)(0, int(*reinterpret_cast<const int16_t*>(host + (music ? 0x85E : 0x85C))))) / 10.f;
}
}
