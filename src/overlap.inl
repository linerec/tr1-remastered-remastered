// The finished picture is handed over as soon as the card is done with it, while the next one is already being drawn (overlap.h). That one goes
// on the sheet (sheet_begin), so the window's own buffer stays as it is until then; at its end at the latest the one before must be out.
// Only at Home, in full screen, in the way that waits for the card.
struct Later {
    using Sync = void*;
    Sync(RK_API* fence_)(GLenum, unsigned) = nullptr;
    GLenum(RK_API* wait_)(Sync, unsigned, unsigned long long) = nullptr;
    void(RK_API* drop_)(Sync) = nullptr;
    void(RK_API* flush_)() = nullptr;
    bool tried = false, ok = false;
    HDC dc = nullptr;
    bool unseen = false;
    Sync fence = nullptr;
    int screen[2] = {};
    Overlap pick;
    LARGE_INTEGER from = {};                     // when the last picture was out of our hands
    LARGE_INTEGER asked = {};                    // the fence, a moment ago
    double waited = 0, lost = 0;                 // of this picture: waiting for the card and the monitor; and over the last seconds
    unsigned shown = 0, kept = 0;
} g_later;
double ms_since(const LARGE_INTEGER& a) {
    LARGE_INTEGER t, f;
    QueryPerformanceCounter(&t); QueryPerformanceFrequency(&f);
    return 1000.0 * (t.QuadPart - a.QuadPart) / f.QuadPart;
}
// A test's window behind the others has no monitor to wait for: sixty a second by the clock.
void unseen_pace() {
    static SwapWait off;
    off.period = 1000. / 60.;
    off.interval = 1;
    LARGE_INTEGER freq;
    QueryPerformanceFrequency(&freq);
    pace_home(off, freq);
}
void later_show(bool must) {
    Later& l = g_later;
    if (!g_later_waits) return;
    LARGE_INTEGER t;
    QueryPerformanceCounter(&t);
    const GLenum r = l.wait_(l.fence, 0, must ? 100000000ull : 0ull);
    if (!must && r == 0x911B /*GL_TIMEOUT_EXPIRED*/) return;
    g_later_waits = false;
    if (r != 0x911A /*GL_ALREADY_SIGNALED*/ && r != 0x911C /*GL_CONDITION_SATISFIED*/ && g.Finish) g.Finish();
    l.drop_(l.fence);
    l.fence = nullptr;
    // (screens_settle: a picture handed over while the screens change their shape ended the game)
    if (GetSystemMetrics(SM_CXSCREEN) == l.screen[0] && GetSystemMetrics(SM_CYSCREEN) == l.screen[1] && WindowFromDC(l.dc)) {
        if (l.unseen) unseen_pace(); else swap_before(l.dc, true);
        g.SwapBuffers(l.dc);
        if (!l.unseen) swap_after();
    }
    l.waited += ms_since(t);
}
// Between the strokes of the next one, every third of a millisecond: is it done?
void later_peek() {
    Later& l = g_later;
    if (ms_since(l.asked) < .33) return;
    QueryPerformanceCounter(&l.asked);
    later_show(false);
}
// At the end of a picture: true, and it is kept back; false, and it goes over at once, as always.
bool later_keep(HDC dc, bool sheet, bool unseen) {
    Later& l = g_later;
    if (!l.tried) {
        l.tried = true;
        static const HMODULE ogl = GetModuleHandleW(L"opengl32.dll");
        l.flush_ = reinterpret_cast<decltype(l.flush_)>(GetProcAddress(ogl, "glFlush"));
        l.ok = load(l.fence_, "glFenceSync") && load(l.wait_, "glClientWaitSync") && load(l.drop_, "glDeleteSync") && l.flush_;
    }
    const bool may = l.ok && g_overlap && sheet && g_level.ok && g_level.number == 0 && rock_mod.on &&
                     (unseen || g_sw.mode == 1 && !g_sw.window && g_sw.interval == 1 && !g_sw.driver.timed()) && g_pp.done == frame_id() && !images::peeking();
    if (!may || !l.pick.on()) return false;
    l.dc = dc;
    l.screen[0] = GetSystemMetrics(SM_CXSCREEN); l.screen[1] = GetSystemMetrics(SM_CYSCREEN);
    l.fence = l.fence_(0x9117 /*GL_SYNC_GPU_COMMANDS_COMPLETE*/, 0);
    if (!l.fence) return false;
    l.flush_();
    l.unseen = unseen;
    card::between = [] { if (g_later_waits) later_peek(); };
    ++l.kept;
    g_later_waits = true;
    return true;
}
void later_tell() {
    Later& l = g_later;
    if (l.shown) log("rock: %u of %u pictures side by side, %.2f ms each waiting for the card and the monitor; the processor's own %.1f, the card's %.1f", l.kept, l.shown,
                     l.lost / l.shown, l.pick.cpu, l.pick.gpu);
    l.lost = 0; l.shown = l.kept = 0;
}
// Once a picture, when it is out of our hands. gpu: the card's milliseconds of one a few pictures back, or less than nothing.
void later_count(double gpu) {
    Later& l = g_later;
    if (l.from.QuadPart) {
        const double busy = ms_since(l.from) - l.waited;
        if (g_level.ok && g_level.number == 0 && l.pick.frame(busy, gpu, monitor_ms()))
            log("rock: the processor's %.1f ms and the card's %.1f: %s", l.pick.cpu, l.pick.gpu, l.pick.on() ? "side by side" : "in turns");
        l.lost += l.waited; ++l.shown;
    }
    l.waited = 0;
    QueryPerformanceCounter(&l.from);
}
