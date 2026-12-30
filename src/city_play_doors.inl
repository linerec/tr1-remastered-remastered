// Match the shop's recess and the net's 0.42-block doorstep as lotsof.py does.
bool front(const Place& q) { return q.kind <= Shutter; }
#ifdef CITY_PLAY_TEST
citizens::Citizens test_book;
const citizens::Citizens* life_book() { return test_book.ready() ? &test_book : nullptr; }
#endif
void occupants() {
#ifndef CITY_PLAY_VIEW
    if (const auto* book = life_book()) {
        std::vector<int> adult(size_t(book->places()),-1);
        for (int id = 0; id < book->citizens(); ++id) {
            int h = book->home(unsigned(id));
            if (h >= 0 && h < book->places() && adult[h] < 0 && book->age(unsigned(id)) >= 18) adult[h] = id;
        }
        for (Place& q : town.all) if (front(q) && q.home >= 0 && q.home < book->places() && adult[q.home] >= 0) {
            q.citizen = adult[q.home];
            const int years = book->age(unsigned(q.citizen));
            bool woman = book->woman(unsigned(q.citizen));
            q.who = years >= 65 ? (woman ? OldWoman : OldMan) : years < 23 ? Student : woman ? Woman : Man;
        }
    }
#endif
}
void fronts(const File& f) {
    size_t nf, ng, nr, np;
    auto* a = f.get<Facade>("FACD",nf);
    auto* cells = f.get<uint16_t>("GRID",ng);
    auto* rooms = f.get<rooms::House>("ROOM",nr);
    auto* net = f.get<traffic::Place>("WPLC",np);
    std::vector<uint8_t> inside(ng,0);
    for (size_t j = 0; j < nr; ++j) {
        const auto& h = rooms[j];
        for (unsigned i = 0; i < h.cells && h.cell+i < ng; ++i) inside[h.cell+i] = 1;
        for (unsigned i = 0; i < h.cells2 && h.cell2+i < ng; ++i) inside[h.cell2+i] = 1;
    }
    for (size_t j = 0; j < nf; ++j) {
        const auto& w = a[j];
        for (unsigned k = 0; k < unsigned(w.cols)*w.rows; ++k) {
            const unsigned index = w.grid+k;
            if (index >= ng || inside[index]) continue;
            int m = cells[index];
            const bool shop = m == 39 || m == 42;
            Kind kind = shop ? Shop : m == 13 || m == 4 || m == 43 || m == 47 ? Door :
                m == 26 || m == 44 ? Shutter : (m >= 6 && m <= 9) || m == 0 || (m >= 14 && m <= 20) ? Sash : Kinds;
            if (kind == Kinds) continue;
            Place q{kind,{w.o[0],w.o[1],w.o[2]},w.along[0],w.along[1],w.seed^(k*2654435u),int(index)};
            q.p = q.at((float(k%w.cols)+(shop ? .86f : .5f))*w.cell[0],float(k/w.cols)*w.cell[1],0);
            q.wide = w.cell[0];
            if (front(q)) {
                q.who = Who(mix(q.seed)%4);
                const V3 p = q.at(0,0,.42f*B);
                float best = sq(.3f*B);
                for (size_t i = 0; i < np; ++i) {
                    const float d = sq(net[i].x-p.x)+sq(net[i].z-p.z);
                    if (d < best && !net[i].kind) { q.home = int(i); best = d; }
                }
            }
            town.add(q);
        }
    }
    for (auto& q : town.all) if (front(q)) {
        float best = sq(3400);
        town.around(q.p,1850,[&](int i, const Place& w) {
            if (w.kind != Sash || w.c*q.c+w.s*q.s < .99f) return;
            V3 d = q.local(w.p);
            const float r = sq(d.x)+sq(d.y-1540);
            if (d.y >= 1050 && d.y < 2700 && std::fabs(d.z) < 48 && r < best) { best = r; q.window = i; }
        });
    }
    occupants();
}
When time_of(float hour) {
    return hour < 5 ? Small : hour < 11 ? Morning : hour < 17 ? Day : hour < 21 ? Evening : Night;
}
bool in(const Place& q, const Her& h) {
#ifndef CITY_PLAY_VIEW
    if (q.citizen >= 0) if (const auto* b = life_book())
        return b->place_at(unsigned(q.citizen),b->plan(h.day-87),h.hour) == q.home;
#endif
    const bool sunday = h.day%7 == 4;
    if (q.kind == Shop) return h.hour >= (sunday ? 11 : 8) && h.hour < (sunday ? 16 : 18);
    if (q.kind == Shutter) return h.hour >= 7 && h.hour < 17 && !sunday;
    return h.hour < 8 || h.hour >= 18 || sunday || h.rain > .35f || mix(q.seed+unsigned(h.day))%4 == 0;
}
void ring(int i, const Place& q, bool held, bool look) {
    Visit& v = g.visit;
    if (i != v.id || g.tick-v.last > 330 || v.looking) v = {};
    const int gap = g.tick-v.last;
    v.id = i; v.last = g.tick; v.fled = false; v.looking = look;
    const bool home = in(q,g.her);
    const V3 p = q.at(0,540,30);
    if (look) {
        peek(i);
        v.then = home ? Light : Quiet; v.delay = 0;
        sound("creak",p,.32f,1.4f);
        say(!home ? Words{L"The coats are in. Nobody else is.",L"\uc678\ud22c\ub9cc \uc9d1\uc5d0 \uc788\ub124."} :
            q.seed&1 ? Words{L"A little boat in a gilt frame.",L"\uae08\ube5b \uc561\uc790 \uc18d\uc5d0 \uc791\uc740 \ubc30\uac00 \uc788\ub124."} :
            Words{L"Two coats. One peg left.",L"\uc678\ud22c \ub450 \ubc8c. \uc637\uac78\uc774 \ud558\ub098\uac00 \ube44\uc5c8\ub124."});
        return;
    }
    if (q.kind == Door || q.kind == Shop) odd::tried(i,!held);
    ++v.rings;
    v.rat = v.rings >= 3 && v.previous >= 3 && v.previous < 15 && gap >= 3 && gap <= 17 && std::abs(gap-v.previous) <= 6;
    v.previous = gap;
    sound(held ? "hit_wood" : q.kind == Shutter ? "shutter" : q.kind == Shop ? "bell_pub" : "bell_cycle",
          p,.5f,.82f+.04f*float(q.seed%9));
    const Who who = home ? q.who : Nobody;
    const auto& h = g.her;
    const When time = time_of(h.hour);
    const Reply* selected = nullptr;
    int best = -1;
    for (const Reply& r : answers) {
        if (r.who != who || r.ring != (std::min)(4,v.rings)) continue;
        const bool chain = v.chain && v.chain == r.chain;
        if (!chain && r.when != Any && r.when != time && !(r.when == Rain && h.rain > .1f) &&
            !(r.when == Sunday && h.day%7 == 4) && !(r.when == December && h.day >= 334)) continue;
        if (r.chain && r.ring > 1 && !chain) continue;
        const int score = (chain ? 1000 : r.when == Any ? 0 : 200)+int(mix(q.seed+unsigned(&r-answers))%150);
        if (score > best) { selected = &r; best = score; }
    }
    v.delay = (time == Small ? 46 : 20)+int(q.seed%17);
    v.source = {L"Inside",L"\ubb38 \uc548\ucabd"};
    if (selected) {
        v.line = selected->line; v.then = selected->then; v.chain = selected->chain;
        if (!std::wcscmp(selected->how,L"window")) v.source = {L"Upstairs",L"\uc704\uce35"};
        if (!std::wcscmp(selected->how,L"letterbox")) v.source = {L"Letterbox",L"\uc6b0\ud3b8\ud568"};
        if (!std::wcscmp(selected->how,L"intercom")) v.source = {L"Intercom",L"\uc778\ud130\ud3f0"};
    }
    else if (!home) { v.then = Quiet; v.line = {}; }
    else if (v.rings == 1 && (time == Small || time == Night)) {
        v.then = Light; v.line = {L"Do you know what time it is?",L"\uc9c0\uae08 \uba87 \uc2dc\uc778\uc9c0 \uc544\uc138\uc694?"};
    } else if (v.rings == 2) {
        v.then = Window; v.line = {L"Up here. The latch sticks.",L"\uc704\uc608\uc694. \ube57\uc7a5\uc774 \uc798 \uc548 \uc5f4\ub824\uc694."};
    } else if (v.rings == 3) {
        v.then = Note; v.line = {L"Write it down. There's a pencil on the sill.",L"\uc801\uc5b4 \uc8fc\uc138\uc694. \ucc3d\ud131\uc5d0 \uc5f0\ud544\uc774 \uc788\uc5b4\uc694."};
    } else if (v.rings > 3) { v.then = Dark; v.line = {}; }
    else { v.then = Light; v.line = {L"Who is it?",L"\ub204\uad6c\uc138\uc694?"}; }
    if (v.rat && home) {
        v.then = Window; v.delay = 15;
        v.line = {L"That's our knock. Who taught you that?",L"\uc6b0\ub9ac \uc9d1 \uc2e0\ud638\uc778\ub370, \ub204\uac00 \uc54c\ub824 \uc92c\uc5b4\uc694?"};
    }
    if (v.then == Window && q.window < 0) v.then = Light;
    if (v.then == Piano) sound("piano_12",p,.48f);
}
void answer() {
    Visit& v = g.visit;
    int t = g.tick-v.last;
    if (v.id < 0 || t > 220) return;
    const Place& q = town.all[v.id];
    if (span(g.her.p-q.p) > sq(16000)) { v = {}; return; }
    if (!v.looking && !v.fled && t < v.delay+36 && span(g.her.p-q.p) > sq(1850) && v.then != Quiet && in(q,g.her)) {
        v.fled = true; v.delay = t+5; v.then = q.window >= 0 ? Window : Dog;
        v.line = {L"That's quite all right. I needed the exercise.",L"\uad1c\ucc2e\uc544\uc694. \uc800\ub3c4 \uc6b4\ub3d9 \uc880 \ud574\uc57c\uc8e0."};
    }
    const V3 p = q.at(0,510,0);
    if (t == 4 && !v.looking && v.rat) sound("hit_wood",p,.44f,1.24f);
    if (t == v.delay-9 && v.then == Piano) sound("piano_17",p,.32f);
    if (t == v.delay && !v.looking) {
        if (v.then == Dog) sound("dog",p,.55f);
        if (v.then == Window || v.then == Note) sound("creak",p,.33f);
        if (v.then == Piano) sound("hit_wood",p,.28f,.68f);
        if (v.line.en[0]) say(v.line,115,v.then == Note ? Words{L"In pencil",L"\uc5f0\ud544\ub85c \uc4f4 \uba54\ubaa8"} : v.source);
    }
    t -= v.delay;
    if ((!v.looking && v.then == Quiet) || v.then == Dark || t < -9 || t > 150) return;
    const float rise = ease(float(t+9)*.16f)*ease(float(150-t)*.08f);
    if (v.then == Note || v.looking) {
        const float y = v.looking ? 578.f : 154.f;
        block(q,0,y,-68,176,50,15,0x96632A);
        block(q,0,y,-59,150,29,6,0x201A14);
        if (!v.looking) block(q,0,y+2,-65+88*rise,138,6,182,0xFFF3CA,.25f);
        else block(q,0,y,-54,122,17,3,0xEDAF67,rise);
        return;
    }
    if (q.window < 0) return;
    const Place& w = town.all[q.window];
    const Mat m=face(w);
    float open_=v.then==Window ? ease(float(t)*.061f)*ease(float(144-t)*.06f) : 0;
    float bottom=373+438*open_;
    if (art.n>=380) return;
    put(Id(HALL_+q.seed%3),w.at(0,561,-14),m*scale(2.03f,5.8f,.98f),0xFFFFFF,rise);
    art.part[art.n-1].seed=q.seed%3==1 ? 1.f : -1.f;
    for (float s : {-1.f,1.f}) {
        block(w,261*s,712,118,26,746,228,0xBEAE94,.06f);
        block(w,242*s,712,221,18,708,24,0xE3DAC6);
        float pull=135+36*open_+9*std::sin(float(t)*.094f+s);
        put(DRAPE_,w.at(s*pull,1054,108),m*scale(-s,1,1)*rz(.015f*std::sin(float(t)*.08f)),0xFFFFFF,.10f,yeargl::HANG);
        if (art.n) art.part[art.n-1].loose=.032f;
    }
    block(w,0,1060,112,553,38,251,0xBEB29D);
    block(w,0,350,142,570,46,315,0xBCB39F);
    block(w,0,322,140,534,22,266,0x786956);
    block(w,0,828,207,476,21,16,0xC8BDA6);
    block(w,0,bottom,234,476,34,27,0xF1E5CC);
    block(w,0,(bottom+1042)/2,218,15,1042-bottom,17,0xDFD4BC);
    block(w,0,bottom+19,251,52,8,12,0xAC7932);
    if (open_>.68f) {
        int look = -1;
#ifdef PLAY_GAME
        if (q.citizen >= 0) look = int(life_look(unsigned(q.citizen)));
#endif
        const char* kinds[] = {"oldwoman","oldman","woman","man","girl","youngwoman","man"};
        float step=ease((open_-.68f)*3.125f);
        actor(w,w.at(0,-56,40+72*step),ActRail,float(t)/30,kinds[q.who],look);
    }
    // Apron below the sill hides the feet in the shallow bay.
    block(w,0,124,112,505,393,219,0x514133);
    for (int j=-4;j<=4;++j) block(w,53.f*j,127,228,49,363,10,0x76543A);
    for (float y : {-52.f,296.f}) block(w,0,y,238,522,27,22,0xA1835D);
}
