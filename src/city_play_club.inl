// The slate survives the night. Only the watch in her hand is lost when she leaves town.
struct Book {
    uint32_t magic = 0x314A5453, rubbings = 0, garden = 0, last = 6, elapsed = 0, times[6] = {}, check = 0, heard = 0;
};
struct Club {
    Book book;
    int watch = -1, started = 0, page = -1, spoke = 0, changed = 0, found = -1, at = 0;
    bool dirty = false;
    std::wstring path;
} club;
struct Route { float u, v, x, z, high; int plate; Words name; };
constexpr Route routes[] = {
#include "city_play_routes.inl"
};
struct Present { float x,z,y; int roof, thing; const char* what; };
constexpr Present presents[] = {
#include "city_play_finds.inl"
};
int count_bits(unsigned n) { int c = 0; while (n) { n &= n-1; ++c; } return c; }
bool found(int n) { return (club.book.rubbings & (1u<<n)) != 0; }
unsigned checksum(const Book& b) {
    unsigned v = b.magic;
    const auto* p = reinterpret_cast<const unsigned char*>(&b);
    for (size_t i = 0; i < offsetof(Book,check); ++i) v = (v^p[i])*16777619u;
    return v ^ (b.heard*2654435761u);
}
bool valid(const Book& b) {
    return b.magic == Book{}.magic && b.last <= 6 && b.rubbings < 64 && b.garden < 2 && b.heard < 16 && b.check == checksum(b);
}
void read_club() {
    club = {};
#ifdef PLAY_GAME
    if (cfg_testing()) return;
    wchar_t root[MAX_PATH];
    DWORD n = GetEnvironmentVariableW(L"LOCALAPPDATA",root,MAX_PATH);
    if (!n || n >= MAX_PATH-40) return;
    club.path = std::wstring(root)+L"\\TRR";
    if (!CreateDirectoryW(club.path.c_str(),nullptr) && GetLastError() != ERROR_ALREADY_EXISTS) { club.path.clear(); return; }
    club.path += L"\\Kingsmere-steeplejacks.bin";
    std::vector<uint8_t> bytes;
    auto state = kept::read(club.path,bytes,4096,[](const std::vector<uint8_t>& b) {
        Book q;
        if (b.size() > sizeof q) return kept::Later;
        if (b.size() != sizeof q && b.size()!=offsetof(Book,heard)) return kept::Broken;
        std::memcpy(&q,b.data(),b.size());
        if (q.magic != Book{}.magic) return kept::Later;
        return valid(q) ? kept::Whole : kept::Broken;
    });
    if (state == kept::NotOurs) club.path.clear();
    if (state == kept::Good) std::memcpy(&club.book,bytes.data(),bytes.size());
#endif
}
void save_club() {
    if (!club.dirty) return;
    club.book.check = checksum(club.book);
#ifdef PLAY_GAME
    if (!club.path.empty() && !kept::write(club.path,&club.book,sizeof(Book))) return;
#endif
    club.dirty = false;
}
void club_places() {
    read_club();
    for (int j = 0; j < 6; ++j) {
        const Route& r = routes[j];
        Place p = site(Brass,r.x,r.z); p.row = j; p.p.y = r.high; p.had = found(j);
        town.add(p);
        if (j == 0 || j == 2 || j == 3) {
            Place q = site(Start,r.u,r.v); q.row = j; town.add(q);
        }
        if (j == 0 || j == 2) {
            p.kind = j == 0 ? Garden : Seat; p.p = p.at(535,0,0); town.add(p);
        }
    }
    size_t count;
    const auto* things = town.file->get<Thing>("THNG",count);
    for (const auto& r : presents) {
        Place q = site(std::strcmp(r.what,"weathercock") ? Find : Vane,r.x+180,1024-r.z);
        q.p.y = r.y; q.row = r.roof;
        if (town.holds) {                                   // the row it had when the list was made; a town built anew counts otherwise: then by its place
            const auto takes = [&](size_t row) {
                Place body = prop_place(things[row],row,q.kind);
                if (dot(body.p-q.p,body.p-q.p) >= sq(65)) return false;
                q = body; q.home = r.roof;
                return true;
            };
            if (unsigned(r.thing) >= count || !takes(size_t(r.thing)))
                for (size_t row = 0; row < count && !takes(row); ++row) {}
        }
        town.add(q);
    }
    Place east = minster(); east.kind = Slate; east.p = east.at(41*M,0,0); east.p.y = paving(east.p);
    town.add(east);
    Place* bench = nullptr;
    float best = 1e10f;
    for (auto& q : town.all) if (q.kind == Bench) {
        float r = span(q.p-minster().p);
        if (r < best) { bench = &q; best = r; }
    }
    if (bench) bench->kind = Walter;
}
void plate(const Place& q) {
    float flash=sat(1-std::abs(float((q.seed+unsigned(g.tick))%133)-6)/6);
    put(BALL,q.at(0,7,0),face(q)*scale(24,6,24),0xC6903F,.13f+.6f*flash);
    block(q,0,13,0,27,3,5,0x704820);
    block(q,0,13,0,4,3,26,0x704820);
}
void club_draw(int i, Place& q, V3 d) {
    if (span(d) > sq(5600)) return;
    const int n = q.row;
    switch (q.kind) {
    case Find:
        if (q.home < 0) {
            block(q,0,40,0,151,80,94,0x947456);
            block(q,0,41,0,14,84,99,0xD6B878);
            block(q,0,41,0,155,84,13,0xD6B878);
        }
        break;
    case Brass:
        plate(q);
        if (found(n) && (g.her.hour >= 18 || g.her.hour < 6)) {
            put(LANTERN,q.at(-184,235,0),face(q)*scale(.65f),0xFFD185,1.3f); shine(q.at(-184,130,0),310);
        }
        break;
    case Slate:
        for (float s : {-218.f,218.f}) block(q,s,322,0,29,688,40,0x553C28);
        block(q,0,556,0,508,327,38,0x68432A);
        block(q,0,556,22,460,274,8,0x293431);
        for (int j = 0; j < 5; ++j) block(q,-32,644-float(j)*41,29,j == 4 ? 144.f : 313.f,6,4,0xABA691);
        break;
    case Walter:
        actor(q,q.at(-130,0,106),g.tick-club.spoke < 110 && club.spoke ? ActSitTalk : ActSitRead,float(g.tick%1800)/30,"oldman");
        if (club.book.rubbings) {
            block(q,218,248,8,81,92,77,0xE9E1CF);
            block(q,218,293,8,71,4,68,0x552E20);
            block(q,266,250,8,26,44,14,0xE9E1CF);
        }
        break;
    case Start:
        block(q,0,220,0,47,440,47,0x424443);
        put(BALL,q.at(0,467,0),face(q)*scale(65,65,21),0xB3924D);
        block(q,0,466,23,7,55,4,0x352815);
        break;
    case Garden:
        q.had = club.book.rubbings != 0;
        if (!club.book.rubbings) break;
        if (club.book.garden) {
            put(DECKCHAIR,q.p,face(q),0x487D6F);
            for (float s : {-340.f,340.f}) put(BUCKET,q.at(s,0,-363),face(q),0xC44229);
        } else block(q,0,120,0,448,240,262,0x645241);
        break;
    case Seat:
        q.had = found(2);
        if (!found(2)) break;
        block(q,0,190,0,365,54,360,0x84452B); block(q,0,380,-161,359,379,46,0x84452B);
        for (float s : {-140.f,140.f}) block(q,s,92,0,31,184,260,0x292724);
        if (floorplay.ride == i) ride(i,q,d,float(g.tick-floorplay.start)/30);
        break;
    default: break;
    }
}
void use_club(int i, Place& q, bool held) {
    auto& b = club.book;
    const int n = q.row;
    const Words walter{L"Walter Tranter",L"\uc6d4\ud130 \ud2b8\ub79c\ud130"};
#ifdef PLAY_GAME
    if (held && (q.kind == Slate || q.kind == Walter)) gaps::page(); // JOY lines
#endif
    if (q.kind == Start) {
        club.watch = held ? -1 : n; club.started = g.tick;
        sound("hit_glass",q.p,.36f);
        say(held ? Words{L"Watch stopped.",L"\uc2dc\uacc4\ub97c \uba48\ucdc4\ub2e4."} : routes[n].name,90,{L"Against the watch",L"\uc2dc\uac04 \uc7ac\uae30"});
    } else if (q.kind == Brass) {
        const bool fresh = !found(n);
        if (fresh) { club.at = g.tick; club.found = n; }
        b.rubbings |= 1u<<n; b.last = unsigned(n); b.elapsed = 0;
        if (club.watch == n) {
            b.elapsed = unsigned(g.tick-club.started);
            if (!b.times[n] || b.elapsed < b.times[n]) b.times[n] = b.elapsed;
            club.watch = -1;
        }
        club.dirty = true; save_club();
        sound("scrape_wood",q.p,.45f);
        say(plates[routes[n].plate],130,{L"Notebook",L"\uc218\ucca9"});
    } else if (q.kind == Walter && !held) {
        int total = count_bits(b.rubbings), next = 0;
        while (next < 6 && found(next)) ++next;
        club.spoke = g.tick;
        static constexpr Words direction[] = {
            {L"Look for the worn ladder by the corner shop on High Street. Go over the slates to the market.",L"\ud558\uc774 \uc2a4\ud2b8\ub9ac\ud2b8 \ubaa8\ud241\uc774 \uac00\uac8c \uc606 \ub0a1\uc740 \uc0ac\ub2e4\ub9ac\ub97c \ucc3e\uc544\uc694. \uc9c0\ubd95\uc744 \ub118\uc5b4 \uc2dc\uc7a5\uae4c\uc9c0 \uac00 \ubd10\uc694."},
            {L"Try the lower west tower of the Minster. Follow the chain to the gallery under the bells.",L"\ub300\uc131\ub2f9 \uc11c\ucabd\uc758 \ub0ae\uc740 \ud0d1\uc5d0\uc11c \uc1e0\uc0ac\uc2ac\uc744 \ub530\ub77c \uc885 \uc544\ub798 \ud68c\ub791\uc73c\ub85c \uac00 \ubd10\uc694."},
            {L"The quay crane has a ladder inside its leg. I used to have my lunch up on that beam.",L"\ubd80\ub450 \uae30\uc911\uae30 \ub2e4\ub9ac \uc548\ucabd\uc5d0 \uc0ac\ub2e4\ub9ac\uac00 \uc788\uc5b4\uc694. \ub09c \uc704\ucabd \ub4e4\ubcf4\uc5d0 \uc62c\ub77c\uac00 \uc810\uc2ec\uc744 \uba39\uace4 \ud588\uc9c0."},
            {L"Mind the quarter-hour on the station clock. You'll be standing just above the bell.",L"\uc5ed \uc2dc\uacc4\ud0d1\uc5d0\uc120 \uc2ed\uc624 \ubd84\ub9c8\ub2e4 \uc870\uc2ec\ud574\uc694. \ubc1c\ubc11\uc5d0\uc11c \uc885\uc774 \uc6b8\ub9ac\uac70\ub4e0."},
            {L"The big wheel goes round. The cap at the top stays put. That's where I'd look.",L"\ub300\uad00\ub78c\ucc28\ub294 \ub3cc\uc544\uac00\ub3c4 \uaf2d\ub300\uae30 \ub36e\uac1c\ub294 \uac00\ub9cc\ud788 \uc788\uc9c0. \ub098\ub77c\uba74 \uac70\uae38 \uc0b4\ud3b4\ubcf4\uaca0\uc5b4\uc694."},
            {L"Seven gardens, one after another. Follow the pegs and keep off the flower beds.",L"\uc815\uc6d0 \uc77c\uacf1 \uac1c\uac00 \uc774\uc5b4\uc838\uc694. \ube68\ub798\uc9d1\uac8c\ub97c \ub530\ub77c\uac00\ub418 \ud654\ub2e8\uc740 \ubc1f\uc9c0 \ub9d0\uc544\uc694."}
        };
        int visit = club.changed++;
        if (next < 6 && visit%2) say(direction[next],145,walter);
        else {
            const int first[] = {1,19,20,25,26,36,37};
            int line = first[total];
            if (visit && total < 5) {
                constexpr int byRoute[] = {8,28,16,22,25,27};
                line = b.last < 6 ? byRoute[b.last] : 2+visit/2%5;
            } else if (total == 6) line += visit%3;
            say(tranter[line],135,walter);
        }
    } else if ((q.kind == Slate || q.kind == Walter) && held && b.rubbings) {
        do { club.page = (club.page+1)%6; } while (!found(club.page));
        say(plates[routes[club.page].plate],135,{L"Notebook",L"\uc218\ucca9"});
    } else if (q.kind == Slate || q.kind == Walter) {
        if (b.last >= 6) say({L"W. Tranter, last up. Left a pencil for the next.",L"\ub9c8\uc9c0\ub9c9 \ub4f1\ubc18\uc790 \uc6d4\ud130 \ud2b8\ub79c\ud130. \ub2e4\uc74c \uc0ac\ub78c\uc744 \uc704\ud574 \uc5f0\ud544\uc744 \ub450\uace0 \uac10."});
        else if (!b.elapsed) say(routes[b.last].name,120,{L"L. Croft, in her own time",L"\ub77c\ub77c \ud06c\ub85c\ud504\ud2b8, \ucc9c\ucc9c\ud788"});
        else {
            swprintf_s(g.en,L"L. Croft   %ls   %u:%02u.%u",routes[b.last].name.en,b.elapsed/1800,b.elapsed/30%60,b.elapsed/3%10);
            swprintf_s(g.ko,L"\ub77c\ub77c \ud06c\ub85c\ud504\ud2b8   %ls   %u:%02u.%u",routes[b.last].name.ko,b.elapsed/1800,b.elapsed/30%60,b.elapsed/3%10);
            say({g.en,g.ko});
        }
    } else if (q.kind == Garden && b.rubbings) {
        b.garden = 1; club.dirty = true; save_club();
        sound("gate",q.p); say({L"The little brass key turns.",L"\uc791\uc740 \ud669\ub3d9 \uc5f4\uc1e0\uac00 \ub3cc\uc544\uac04\ub2e4."});
    } else if (q.kind == Seat && found(2)) use_ground(i,q,held);
    else if (q.kind == Find) say(on_top[q.seed%40]);
}
void club_step() {
    if (club.dirty && g.tick%300 == 0) save_club();
    if (club.watch >= 0 && (g.tick-club.started > 30*900 || span(g.her.p-g.was.p)>sq(3000))) club.watch = -1;
}
