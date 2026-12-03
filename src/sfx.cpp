// Sound player for the mods: synthesized 16-bit mono PCM clips played on a few waveOut voices, so a long sound (the
// nuke's rumble) and short ones (hit ticks) can overlap. Clips are registered with sfx_add() (no device work, fine
// inside Mod::init / DllMain); the voices are opened on the sfx thread the first time something is played, never
// inside DllMain (waveOutOpen there deadlocks on the loader lock).
// Also small synthesis helpers (tone, noise) shared by hitfx.cpp and superweapon.cpp.
#include <cmath>

#include "common.h"

#include <mmsystem.h>

namespace trmod {
namespace {

constexpr int kVoices = 4;
constexpr int kClips = 24;
constexpr int kQueue = 32;

struct Clip { const int16_t* pcm; int n; };
Clip g_clips[kClips];
int g_nclips = 0;
HWAVEOUT g_voice[kVoices] = {};
WAVEHDR g_hdr[kVoices] = {};
bool g_busy[kVoices] = {};
ULONGLONG g_started[kVoices] = {};
volatile LONG g_q[kQueue];
volatile LONG g_qhead = 0;   // written by sfx_play (any thread)
LONG g_qtail = 0;            // sfx thread only
HANDLE g_event = nullptr;
volatile LONG g_thread = 0;  // 0 not started, 1 started
bool g_ok = false;

DWORD WINAPI sfx_thread(LPVOID) {
    WAVEFORMATEX wf = {};
    wf.wFormatTag = WAVE_FORMAT_PCM;
    wf.nChannels = 1;
    wf.nSamplesPerSec = kSfxRate;
    wf.wBitsPerSample = 16;
    wf.nBlockAlign = 2;
    wf.nAvgBytesPerSec = kSfxRate * 2;
    int opened = 0;
    for (int i = 0; i < kVoices; ++i) {
        if (waveOutOpen(&g_voice[i], WAVE_MAPPER, &wf, 0, 0, CALLBACK_NULL) == MMSYSERR_NOERROR) ++opened;
        else g_voice[i] = nullptr;
    }
    g_ok = opened > 0;
    log("sfx: %d sound voice(s) open", opened);
    for (;;) {
        WaitForSingleObject(g_event, INFINITE);
        while (g_qtail != g_qhead) {
            const int id = g_q[g_qtail % kQueue];
            ++g_qtail;
            if (id < 0 || id >= g_nclips || !g_ok) continue;
            // a free voice, or else the one that started longest ago
            int v = -1;
            for (int i = 0; i < kVoices; ++i) {
                if (!g_voice[i]) continue;
                if (!g_busy[i] || (g_hdr[i].dwFlags & WHDR_DONE)) { v = i; break; }
            }
            if (v < 0) {
                ULONGLONG oldest = ~0ull;
                for (int i = 0; i < kVoices; ++i)
                    if (g_voice[i] && g_started[i] < oldest) { oldest = g_started[i]; v = i; }
            }
            if (v < 0) continue;
            if (g_busy[v]) {
                waveOutReset(g_voice[v]);
                waveOutUnprepareHeader(g_voice[v], &g_hdr[v], sizeof(WAVEHDR));
            }
            g_hdr[v] = WAVEHDR{};
            g_hdr[v].lpData = reinterpret_cast<LPSTR>(const_cast<int16_t*>(g_clips[id].pcm));
            g_hdr[v].dwBufferLength = static_cast<DWORD>(g_clips[id].n * 2);
            waveOutPrepareHeader(g_voice[v], &g_hdr[v], sizeof(WAVEHDR));
            waveOutWrite(g_voice[v], &g_hdr[v], sizeof(WAVEHDR));
            g_busy[v] = true;
            g_started[v] = GetTickCount64();
        }
    }
}

}  // namespace

int sfx_add(const int16_t* pcm, int samples) {
    if (!pcm || samples <= 0 || g_nclips >= kClips) return -1;
    g_clips[g_nclips] = Clip{pcm, samples};
    return g_nclips++;
}

void sfx_play(int id) {
    if (id < 0) return;
    if (InterlockedCompareExchange(&g_thread, 1, 0) == 0) {
        g_event = CreateEventW(nullptr, FALSE, FALSE, nullptr);
        HANDLE t = g_event ? CreateThread(nullptr, 0, sfx_thread, nullptr, 0, nullptr) : nullptr;
        if (t) CloseHandle(t);
        else { log("sfx: sound thread failed"); return; }
    }
    if (!g_event) return;
    // One producer in practice (the game thread): store the id first, then publish it.
    g_q[g_qhead % kQueue] = id;
    InterlockedIncrement(&g_qhead);
    SetEvent(g_event);
}

int16_t* sfx_buffer(int ms, int* samples) {
    const int n = kSfxRate * ms / 1000;
    *samples = n;
    auto* b = static_cast<int16_t*>(VirtualAlloc(nullptr, static_cast<size_t>(n) * 2, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE));
    return b;
}

void sfx_mix(int16_t* out, int n, const float* in, double gain) {
    for (int i = 0; i < n; ++i) {
        const double fade = i > n - 96 ? (n - i) / 96.0 : 1.0;   // no click at the end
        double s = in[i] * gain * fade * 32767.0;
        if (s > 32767.0) s = 32767.0;
        if (s < -32768.0) s = -32768.0;
        out[i] = static_cast<int16_t>(s);
    }
}

}  // namespace trmod
