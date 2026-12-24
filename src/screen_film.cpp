// screen_film.h. Desktop Duplication -> D3D11 video processor -> Media Foundation's sink writer, all on a thread of its own.
// Media Foundation is asked for by name: Windows N has none unless its media pack is there, and the mod must start without it.
#include "screen_film.h"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <map>
#include <string>
#include <thread>
#include <type_traits>

#include <d3d11.h>
#include <dxgi1_2.h>
#include <mfapi.h>
#include <mfidl.h>
#include <mfreadwrite.h>
#include <mferror.h>
#include <codecapi.h>

#include "common.h"

#pragma comment(lib, "mfuuid.lib")
#pragma comment(lib, "ole32.lib")

namespace trmod { namespace film {
namespace {
std::atomic<bool> on{false}, ask_stop{false};
std::atomic<int> last{0};

template <class T> struct Com {
    T* p = nullptr;
    Com() = default;
    Com(const Com&) = delete;
    Com& operator=(const Com&) = delete;
    ~Com() { if (p) p->Release(); }
    T* operator->() const { return p; }
    T** out() { if (p) { p->Release(); p = nullptr; } return &p; }
    explicit operator bool() const { return p != nullptr; }
};
struct Media {
    HMODULE plat = nullptr, rw = nullptr;
    decltype(&MFStartup) startup = nullptr;
    decltype(&MFShutdown) shutdown = nullptr;
    decltype(&MFCreateAttributes) attributes = nullptr;
    decltype(&MFCreateMediaType) type = nullptr;
    decltype(&MFCreateDXGIDeviceManager) manager = nullptr;
    decltype(&MFCreateVideoSampleAllocatorEx) allocator = nullptr;
    decltype(&MFCreateSinkWriterFromURL) writer = nullptr;
    bool load() {
        plat = LoadLibraryExW(L"mfplat.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
        rw = LoadLibraryExW(L"mfreadwrite.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
        if (!plat || !rw) return false;
        const auto get = [](HMODULE m, const char* n, auto& f) { f = reinterpret_cast<std::remove_reference_t<decltype(f)>>(reinterpret_cast<void*>(GetProcAddress(m, n))); return f != nullptr; };
        return get(plat, "MFStartup", startup) && get(plat, "MFShutdown", shutdown) && get(plat, "MFCreateAttributes", attributes) &&
               get(plat, "MFCreateMediaType", type) && get(plat, "MFCreateDXGIDeviceManager", manager) &&
               get(plat, "MFCreateVideoSampleAllocatorEx", allocator) && get(rw, "MFCreateSinkWriterFromURL", writer);
    }
};
// The window's client rectangle in the output's own pixels.
bool where(HWND w, const DXGI_OUTPUT_DESC& d, RECT& r) {
    RECT c = {};
    POINT o = {};
    MONITORINFO m = {sizeof m};
    if (!GetClientRect(w, &c) || !ClientToScreen(w, &o) || !GetMonitorInfoW(d.Monitor, &m)) return false;
    const LONG W = d.DesktopCoordinates.right - d.DesktopCoordinates.left, H = d.DesktopCoordinates.bottom - d.DesktopCoordinates.top;
    const double sx = double(W) / (std::max)(1L, m.rcMonitor.right - m.rcMonitor.left), sy = double(H) / (std::max)(1L, m.rcMonitor.bottom - m.rcMonitor.top);
    r.left = (std::max)(0L, LONG(std::lround((o.x - m.rcMonitor.left) * sx)));
    r.top = (std::max)(0L, LONG(std::lround((o.y - m.rcMonitor.top) * sy)));
    r.right = (std::min)(W, LONG(std::lround((o.x + c.right - m.rcMonitor.left) * sx)));
    r.bottom = (std::min)(H, LONG(std::lround((o.y + c.bottom - m.rcMonitor.top) * sy)));
    return r.right - r.left >= 64 && r.bottom - r.top >= 64;
}
const char* record(HWND window, const std::wstring& path, HRESULT& hr, unsigned& pictures, unsigned& missed) {
    Media mf;
    if (!mf.load()) return "no Media Foundation on this Windows";
    if (FAILED(hr = mf.startup(MF_VERSION, MFSTARTUP_LITE))) return "MFStartup";
    struct Down { Media& m; ~Down() { m.shutdown(); } } down{mf};
    wchar_t sys[MAX_PATH];
    GetSystemDirectoryW(sys, MAX_PATH);
    const HMODULE dxgi = LoadLibraryW((std::wstring(sys) + L"\\dxgi.dll").c_str()), d3d = LoadLibraryW((std::wstring(sys) + L"\\d3d11.dll").c_str());
    const auto make = reinterpret_cast<HRESULT(WINAPI*)(REFIID, void**)>(reinterpret_cast<void*>(GetProcAddress(dxgi, "CreateDXGIFactory1")));
    const auto device_of = reinterpret_cast<PFN_D3D11_CREATE_DEVICE>(reinterpret_cast<void*>(GetProcAddress(d3d, "D3D11CreateDevice")));
    if (!make || !device_of) return "no Direct3D 11";
    Com<IDXGIFactory1> factory;
    if (FAILED(hr = make(__uuidof(IDXGIFactory1), reinterpret_cast<void**>(factory.out())))) return "DXGI factory";
    const HMONITOR here = MonitorFromWindow(window, MONITOR_DEFAULTTONEAREST);
    Com<IDXGIAdapter1> card;
    Com<IDXGIOutput1> screen;
    DXGI_OUTPUT_DESC desc = {};
    for (UINT i = 0; !screen && factory->EnumAdapters1(i, card.out()) == S_OK; ++i) {
        Com<IDXGIOutput> o;
        for (UINT k = 0; card->EnumOutputs(k, o.out()) == S_OK; ++k)
            if (SUCCEEDED(o->GetDesc(&desc)) && desc.Monitor == here) { o->QueryInterface(screen.out()); break; }
        if (screen) break;
    }
    if (!screen) return "the monitor was not found";
    Com<ID3D11Device> dev;
    Com<ID3D11DeviceContext> ctx;
    const D3D_FEATURE_LEVEL want[] = {D3D_FEATURE_LEVEL_11_1, D3D_FEATURE_LEVEL_11_0};
    if (FAILED(hr = device_of(card.p, D3D_DRIVER_TYPE_UNKNOWN, nullptr, D3D11_CREATE_DEVICE_BGRA_SUPPORT | D3D11_CREATE_DEVICE_VIDEO_SUPPORT, want, 2,
                              D3D11_SDK_VERSION, dev.out(), nullptr, ctx.out()))) return "Direct3D device";
    { Com<ID3D10Multithread> many; if (SUCCEEDED(dev->QueryInterface(many.out()))) many->SetMultithreadProtected(TRUE); }
    { Com<IDXGIDevice> low; if (SUCCEEDED(dev->QueryInterface(low.out()))) low->SetGPUThreadPriority(-2); }      // the game first
    Com<IDXGIOutputDuplication> dup;
    if (FAILED(hr = screen->DuplicateOutput(dev.p, dup.out()))) return "the screen cannot be read";
    DXGI_OUTDUPL_DESC dd = {};
    dup->GetDesc(&dd);
    RECT r = {};
    if (!where(window, desc, r)) return "the window is not on the screen";
    const UINT w = UINT(r.right - r.left), h = UINT(r.bottom - r.top);
    const double k = (std::min)(1.0, 2560.0 / w);
    const UINT W = UINT(w * k) & ~1u, H = UINT(h * k) & ~1u;

    Com<ID3D11Texture2D> shot;
    D3D11_TEXTURE2D_DESC td = {};
    td.Width = dd.ModeDesc.Width; td.Height = dd.ModeDesc.Height; td.MipLevels = td.ArraySize = 1; td.Format = dd.ModeDesc.Format;
    td.SampleDesc.Count = 1; td.Usage = D3D11_USAGE_DEFAULT; td.BindFlags = D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE;
    if (FAILED(hr = dev->CreateTexture2D(&td, nullptr, shot.out()))) return "texture";
    Com<ID3D11VideoDevice> vd;
    Com<ID3D11VideoContext> vc;
    Com<ID3D11VideoProcessorEnumerator> en;
    Com<ID3D11VideoProcessor> vp;
    Com<ID3D11VideoProcessorInputView> in;
    if (FAILED(hr = dev->QueryInterface(vd.out())) || FAILED(hr = ctx->QueryInterface(vc.out()))) return "no video processor";
    const D3D11_VIDEO_PROCESSOR_CONTENT_DESC cd = {D3D11_VIDEO_FRAME_FORMAT_PROGRESSIVE, {60, 1}, td.Width, td.Height, {60, 1}, W, H, D3D11_VIDEO_USAGE_OPTIMAL_QUALITY};
    if (FAILED(hr = vd->CreateVideoProcessorEnumerator(&cd, en.out())) || FAILED(hr = vd->CreateVideoProcessor(en.p, 0, vp.out()))) return "video processor";
    D3D11_VIDEO_PROCESSOR_INPUT_VIEW_DESC iv = {};
    iv.ViewDimension = D3D11_VPIV_DIMENSION_TEXTURE2D;
    if (FAILED(hr = vd->CreateVideoProcessorInputView(shot.p, en.p, &iv, in.out()))) return "video input";
    const RECT all = {0, 0, LONG(W), LONG(H)};
    vc->VideoProcessorSetStreamSourceRect(vp.p, 0, TRUE, &r);
    vc->VideoProcessorSetStreamDestRect(vp.p, 0, TRUE, &all);
    vc->VideoProcessorSetOutputTargetRect(vp.p, TRUE, &all);
    vc->VideoProcessorSetStreamAutoProcessingMode(vp.p, 0, FALSE);             // the picture as it is: no "improvements" by the driver
    D3D11_VIDEO_PROCESSOR_COLOR_SPACE rgb = {}, yuv = {};
    yuv.YCbCr_Matrix = 1; yuv.Nominal_Range = D3D11_VIDEO_PROCESSOR_NOMINAL_RANGE_16_235;
    vc->VideoProcessorSetStreamColorSpace(vp.p, 0, &rgb);
    vc->VideoProcessorSetOutputColorSpace(vp.p, &yuv);

    Com<IMFDXGIDeviceManager> manager;
    UINT token = 0;
    if (FAILED(hr = mf.manager(&token, manager.out())) || FAILED(hr = manager->ResetDevice(dev.p, token))) return "device manager";
    const auto shape = [&](IMFMediaType* t, const GUID& sub) {
        t->SetGUID(MF_MT_MAJOR_TYPE, MFMediaType_Video);
        t->SetGUID(MF_MT_SUBTYPE, sub);
        t->SetUINT32(MF_MT_INTERLACE_MODE, MFVideoInterlace_Progressive);
        t->SetUINT64(MF_MT_FRAME_SIZE, UINT64(W) << 32 | H);
        t->SetUINT64(MF_MT_FRAME_RATE, UINT64(60) << 32 | 1);
        t->SetUINT64(MF_MT_PIXEL_ASPECT_RATIO, UINT64(1) << 32 | 1);
        t->SetUINT32(MF_MT_YUV_MATRIX, MFVideoTransferMatrix_BT709);
        t->SetUINT32(MF_MT_VIDEO_NOMINAL_RANGE, MFNominalRange_16_235);
    };
    Com<IMFMediaType> coded, plain;
    if (FAILED(hr = mf.type(coded.out())) || FAILED(hr = mf.type(plain.out()))) return "media type";
    shape(coded.p, MFVideoFormat_H264);
    coded->SetUINT32(MF_MT_AVG_BITRATE, UINT32((std::min)(90e6, W * double(H) * 60 * .27)));       // near enough to nothing lost
    coded->SetUINT32(MF_MT_MPEG2_PROFILE, eAVEncH264VProfile_High);
    shape(plain.p, MFVideoFormat_NV12);
    Com<IMFAttributes> how, pool_how;
    if (FAILED(hr = mf.attributes(how.out(), 4)) || FAILED(hr = mf.attributes(pool_how.out(), 2))) return "attributes";
    how->SetUINT32(MF_READWRITE_ENABLE_HARDWARE_TRANSFORMS, TRUE);
    how->SetUINT32(MF_SINK_WRITER_DISABLE_THROTTLING, TRUE);
    how->SetUnknown(MF_SINK_WRITER_D3D_MANAGER, manager.p);
    Com<IMFSinkWriter> writer;
    DWORD stream = 0;
    if (FAILED(hr = mf.writer(path.c_str(), nullptr, how.p, writer.out()))) return "the file";
    if (FAILED(hr = writer->AddStream(coded.p, &stream)) || FAILED(hr = writer->SetInputMediaType(stream, plain.p, nullptr))) return "the H.264 coder";
    if (FAILED(hr = writer->BeginWriting())) return "the coder's start";
    Com<IMFVideoSampleAllocatorEx> pool;
    if (FAILED(hr = mf.allocator(__uuidof(IMFVideoSampleAllocatorEx), reinterpret_cast<void**>(pool.out())))) return "samples";
    pool->SetDirectXManager(manager.p);
    pool_how->SetUINT32(MF_SA_D3D11_BINDFLAGS, D3D11_BIND_RENDER_TARGET);
    if (FAILED(hr = pool->InitializeSampleAllocatorEx(3, 24, pool_how.p, plain.p))) return "sample textures";

    std::map<ID3D11Texture2D*, ID3D11VideoProcessorOutputView*> views;
    struct Views { decltype(views)& v; ~Views() { for (auto& q : v) q.second->Release(); } } release{views};
    LARGE_INTEGER fq, t0, now;
    QueryPerformanceFrequency(&fq);
    QueryPerformanceCounter(&t0);
    LONGLONG before = -1;
    const char* wrong = nullptr;
    while (!ask_stop.load()) {
        QueryPerformanceCounter(&now);
        if (now.QuadPart - t0.QuadPart > 60 * fq.QuadPart || !IsWindow(window)) break;
        DXGI_OUTDUPL_FRAME_INFO info = {};
        Com<IDXGIResource> got;
        hr = dup->AcquireNextFrame(50, &info, got.out());
        if (hr == DXGI_ERROR_WAIT_TIMEOUT) continue;
        if (FAILED(hr)) { wrong = "the screen changed while it was filmed"; break; }            // what there is till now is kept
        if (info.LastPresentTime.QuadPart) {                                                    // else only the pointer moved
            missed += info.AccumulatedFrames > 1 ? info.AccumulatedFrames - 1 : 0;
            Com<ID3D11Texture2D> pic;
            Com<IMFSample> sample;
            for (int i = 0; i < 20 && pool->AllocateSample(sample.out()) == MF_E_SAMPLEALLOCATOR_EMPTY; ++i) Sleep(2);
            if (sample && SUCCEEDED(got->QueryInterface(pic.out()))) {
                ctx->CopyResource(shot.p, pic.p);
                Com<IMFMediaBuffer> buffer;
                Com<IMFDXGIBuffer> on_card;
                Com<ID3D11Texture2D> to;
                UINT slice = 0;
                if (SUCCEEDED(sample->GetBufferByIndex(0, buffer.out())) && SUCCEEDED(buffer->QueryInterface(on_card.out())) &&
                    SUCCEEDED(on_card->GetResource(__uuidof(ID3D11Texture2D), reinterpret_cast<void**>(to.out()))) && SUCCEEDED(on_card->GetSubresourceIndex(&slice))) {
                    ID3D11VideoProcessorOutputView*& view = views[to.p];
                    if (!view) {
                        D3D11_VIDEO_PROCESSOR_OUTPUT_VIEW_DESC ov = {};
                        ov.ViewDimension = D3D11_VPOV_DIMENSION_TEXTURE2D;
                        vd->CreateVideoProcessorOutputView(to.p, en.p, &ov, &view);
                    }
                    D3D11_VIDEO_PROCESSOR_STREAM s = {};
                    s.Enable = TRUE;
                    s.pInputSurface = in.p;
                    LONGLONG t = LONGLONG(double(info.LastPresentTime.QuadPart - t0.QuadPart) * 1e7 / double(fq.QuadPart));
                    if (t <= before) t = before + 1;
                    if (view && SUCCEEDED(vc->VideoProcessorBlt(vp.p, view, 0, 1, &s))) {
                        DWORD bytes = 0;
                        buffer->GetMaxLength(&bytes);
                        buffer->SetCurrentLength(bytes);
                        sample->SetSampleTime((std::max)(0ll, t));
                        sample->SetSampleDuration(166667);
                        if (FAILED(hr = writer->WriteSample(stream, sample.p))) { wrong = "the coder"; dup->ReleaseFrame(); break; }
                        before = t;
                        ++pictures;
                    }
                }
            } else ++missed;
        }
        dup->ReleaseFrame();
    }
    const HRESULT end = pictures ? writer->Finalize() : E_FAIL;
    if (FAILED(end)) { hr = end; return wrong ? wrong : "the end of the file"; }
    if (wrong) log("film: ended early: %s (0x%08lX)", wrong, static_cast<unsigned long>(hr));
    log("film: %u pictures of %ux%u (the window %ux%u), %u of the monitor's missed", pictures, W, H, w, h, missed);
    return nullptr;
}
}  // namespace

bool start(HWND window, const wchar_t* path) {
    if (!window || !path || on.exchange(true)) return false;
    ask_stop = false;
    last = 0;
    const bool goes = shortage::spare(shortage::Picture, [&] { std::thread([window, file = std::wstring(path)] {
        const HRESULT com = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
        SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_ABOVE_NORMAL);      // short work, every picture of the monitor
        HRESULT hr = S_OK;
        unsigned pictures = 0, missed = 0;
        const char* wrong = "no memory";
        shortage::spare(shortage::Picture, [&] { wrong = record(window, file, hr, pictures, missed); });
        if (wrong) log("film: not saved: %s (0x%08lX)", wrong, static_cast<unsigned long>(hr));
        if (SUCCEEDED(com)) CoUninitialize();
        last = wrong ? -1 : 1;
        on = false;
    }).detach(); });
    if (!goes) on = false;
    return goes;
}
void stop() { ask_stop = true; }
bool running() { return on.load(); }
int outcome() { return on.load() ? 0 : last.load(); }
} }
