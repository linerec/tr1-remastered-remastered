// The shell of our own films (film_loop.h): the program's calls in their order, the keys, and what is left behind.
static std::string g_calls;
static uint32_t g_down = 0;
void film_shell() {
    say("the shell of a film\n");
    start(0);
    run(10);
    const std::vector<uint8_t> table(g_iface, g_iface + 0x340);
    at<void*>(g_iface, 0x60) = reinterpret_cast<void*>(static_cast<uint32_t(__fastcall*)(void*, uint32_t)>([](void* b, uint32_t) -> uint32_t { memset(b, 0, 16); return g_down; }));
    const auto slot = [](uint32_t o, void* f) { at<void*>(g_iface, o) = f; };
#define NOTE(name, args) reinterpret_cast<void*>(static_cast<void(__fastcall*) args>([] args { g_calls += name " "; }))
    slot(0x118, NOTE("present", ())); slot(0x120, NOTE("limit", ())); slot(0xF8, NOTE("rate", ())); slot(0x2F0, NOTE("tick", ())); slot(0xB0, NOTE("clock", ()));
    slot(0x2A8, NOTE("no_music", ())); slot(0x268, NOTE("no_samples", (int))); slot(0x160, NOTE("target", (int, int, int, int))); slot(0x150, NOTE("viewport", (int, int, int, int))); slot(0x158, NOTE("scissor", (int, int, int, int)));
    static int volume = -1; slot(0x2B0, reinterpret_cast<void*>(static_cast<void(__fastcall*)(int)>([](int v) { volume = v; }))); at<int16_t>(g_iface, 0x85E) = 7;
    global<int32_t>(0x41D778) = 98;
    const std::string there = where();
    {
        g_down = 0x100000;                                    // enter is held as it begins
        film::Loop l(true); int w = 0, h = 0;
        const bool begun = l.begin(w, h);
        check(begun && w > 100 && h > 100 && volume == 180 && at<int32_t>(g_iface, 0x6BC) == 1, "it begins, %d x %d", w, h);
        check(g_calls.find("no_music no_samples") != std::string::npos && !l.begin(w, h), "Home's music and noises stop; a second begin is refused");
        int seen = 0; for (int i = 0; i < 5; ++i) seen += !l.picture() || l.held() || l.pressed();
        check(!seen, "what was held at the start does not count");
        g_down = 0; l.picture(); g_down = 0x200000; l.picture(); const bool first = l.pressed() && l.held(); l.picture(); const bool still = !l.pressed() && l.held(); g_down = 0; l.picture();
        check(first && still && !l.held(), "a key pressed: once pressed, then held, then let go");
        g_down = 0x100000; l.picture(); g_down = 0x300000; l.picture(); check(l.pressed(), "the other key while one is down is pressed too"); g_down = 0;
        g_calls.clear(); l.show(); check(g_calls == "present limit rate ", "shown the program's way: %s", g_calls.c_str());
        check(!l.paused(), "not paused"); at<int32_t>(g_exe, 0x41F1C8) = 1; check(l.paused() && l.picture(), "minimised: paused, and it comes back at once"); at<int32_t>(g_exe, 0x41F1C8) = 0;
        g_quit = 1; check(!l.picture(), "the player closes the game: leave"); g_quit = 0;
        g_down = 0x100000; g_calls.clear();
    }
    check(at<int32_t>(g_iface, 0x6BC) == 0 && g_calls.find("target viewport scissor") != std::string::npos && g_calls.rfind("clock ") == g_calls.size() - 6, "left as the old films leave it: %s", g_calls.c_str());
    check((at<uint32_t>(g_iface, 0x6E4) & 0x100000) && !(global<uint32_t>(0x420A74) & 0x100000), "the key that ended it is still held and does nothing (mask %X)", at<uint32_t>(g_iface, 0x6E4));
    check(where() == there && g_running, "Home as it was (%s)", where().c_str());
    { g_calls.clear(); film::Loop never; } check(g_calls.empty(), "one that never began leaves everything alone");
    // film watch
    static std::string asked; film::player() = [](const film::Due& d) { asked = std::string(d.place) + "/" + d.old + (d.live ? " live" : "") + (d.due ? " due" : ""); return true; };
    check(film::watch("SNOW") && film::watching(), "SNOW"); film::watch_now(); check(asked == "caves/SNOW.FMV live" && !film::watching(), "%s", asked.c_str());
    check(film::watch("ancient.fmv"), "ancient.fmv"); film::watch_now(); check(asked == "wall/ANCIENT.FMV live", "%s", asked.c_str());
    check(film::watch("mountain_gate"), "mountain_gate"); film::watch_now(); check(asked == "mountain_gate/ live", "%s", asked.c_str());
    check(!film::watch("nosuch") && !film::watch("") && !film::watching(), "an unknown name asks for nothing");
    film::player() = nullptr;
    memcpy(g_iface, table.data(), table.size());
}
