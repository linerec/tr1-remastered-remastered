// Offline. Run with the directory containing city.trc and citizens.dat.
#include <chrono>
#include <cstdlib>
#define NOMINMAX
#include "../src/quest.h"
#define CITY_PLAY_TEST
#include "../src/city_play.cpp"
// The launcher consumes the offers and reports the one target hit.
namespace trmod { namespace hook {
int sought=-1, offers=0, tugId=-1;
void fitting(int kind,int id,float,float,float) {
    if (kind==Street && id==sought) ++offers;
}
bool pulled(int kind,int id) {
    if (kind!=Street || id!=tugId) return false;
    tugId=-1;
    return true;
}
} }
static size_t allocs = 0;
void* operator new(size_t n) { ++allocs; if (void* p = std::malloc(n ? n : 1)) return p; throw std::bad_alloc(); }
void operator delete(void* p) noexcept { std::free(p); }
void operator delete(void* p, size_t) noexcept { std::free(p); }
#define CHECK(x) do { if (!(x)) { std::printf("failed at %d: %s\n",__LINE__,#x); std::exit(1); } } while (0)
namespace trmod { namespace city { namespace playground {
void run(const std::wstring& dir, const wchar_t* fitted) {
    File data;
    std::string why;
    CHECK(data.load((dir+L"/city.trc").c_str(),why));
    CHECK(test_book.load((dir+L"/citizens.dat").c_str()));
    open(data);
    int fronts_ = 0, known = 0, windows = 0, door = -1;
    std::vector<int> owners;
    for (auto& q : town.all) {
        owners.push_back(q.citizen);
        if (!front(q)) continue;
        ++fronts_;
        if (q.window >= 0) ++windows;
        if (q.citizen >= 0) {
            ++known; CHECK(test_book.home(unsigned(q.citizen)) == q.home);
            CHECK(test_book.age(unsigned(q.citizen)) >= 18);
        }
        if (q.kind == Door && q.window >= 0 && q.citizen < 0 && door < 0) door = int(&q-town.all.data());
    }
    printf("%d fronts, %d real residents, %d upper sashes, %zu places\n",fronts_,known,windows,town.all.size());
    CHECK(fronts_ > 3600 && known > 100 && door >= 0);
    occupants();
    for (size_t i = 0; i < owners.size(); ++i) CHECK(town.all[i].citizen == owners[i]);
    const Place& q = town.all[door];
    Her h;
    h.p = q.at(0,0,390); h.yaw = std::atan2(-q.s,q.c); h.hour = 19;
    auto walk = [&]() { actkey::turn(); tick(h); };
    CHECK(in(q,h));
    Her sunday = h; sunday.hour = 12; sunday.day = 4; CHECK(in(q,sunday));
    for (const auto& shop : town.all) if (shop.kind == Shop && shop.citizen < 0) {
        CHECK(in(shop,sunday) && !in(shop,h)); break;
    }
    CHECK(time_of(3) == Small && time_of(12) == Day && time_of(18) == Evening);
    {   // Before a door of the town, reported 26 December: her bell came and went. Up and down the step, and turned half away, it stays.
        Her b; b.hour = 12; int on = 0, all = 0;
        for (int i = 0; i < 90; ++i) {
            b.p = {195904.f + 150*std::sin(i*.21f), 126.f + (i%5)*8, 100660.f - 60*std::sin(i*.4f)};
            b.yaw = 2.69f + .5f*std::sin(i*.13f); b.air = i%30 == 7;
            actkey::turn(); tick(b);
            if (i > 1) { ++all; on += g.offer >= 0 && town.all[g.offer].kind == Door; }
        }
        printf("the bell of the report: offered %d of %d ticks\n",on,all);
        CHECK(on == all);
        for (int i = 0; i < 3; ++i) { actkey::turn(); Her away; away.p = {1,1,1}; tick(away); }
    }
    for (int i = 0; i < 4; ++i) { actkey::within(actkey::Thing); walk(); CHECK(g.offer < 0); }
    walk(); walk(); CHECK(g.offer == door);
    for (int i = 0; i < 3; ++i) {
        h.down = true; walk(); walk(); h.down = false;
        for (int k = 0; k < 5; ++k) walk();
    }
    CHECK(g.visit.rat && g.visit.rings == 3);
    for (int i = 0; i < 45; ++i) walk();
    CHECK(art.actors == 1);
    h.down = true; h.look = true; walk(); CHECK(g.visit.looking);
    h.down = false; h.look = false; walk();
    h.down = true;
    for (int i = 0; i < 14; ++i) walk();
    CHECK(!g.visit.looking && g.visit.rings == 1);
    h.down = false; h.p = q.at(0,0,2400); walk(); CHECK(g.visit.fled);
    printf("doors OK\n");
    int total[Kinds] = {};
    for (const auto& spot : town.all) ++total[spot.kind];
    printf("doors %d shops %d shutters %d keys %d chalk %d puddles %d stones %d covers %d jets %d awnings %d pipe %d gutter %d signs %d aerial %d roof bells %d finds %d\n",
        total[Door],total[Shop],total[Shutter],total[Keys],total[Chalk],total[Pool],total[Stone],total[Cover],total[Jet],
        total[Awning],total[Pipe],total[Gutter],total[Sign],total[Aerial],total[Bell],total[Find]);
    for (auto lang : {L"en",L"ko"}) {
        quest::Script story;
        quest::load_dir(L"laras_home/quests",lang,story);
        quest::check(story);
        for (const auto& error : story.problems) printf("%s\n",error.c_str());
        CHECK(story.talk_index("sj_jib") >= 0 && story.problems.empty());
    }
    int home = -1;
    for (int i = 0; i < int(town.all.size()); ++i) {
        const auto& x = town.all[i];
        if (x.kind == Door && x.window >= 0 && x.citizen < 0 && mix(x.seed)%11 && std::fabs(x.p.x/B-219.2f)<1 && std::fabs(x.p.z/B-305.5f)<1) home = i;
        if (x.kind == Walter || x.kind == Start || x.kind == Slate || (x.kind == Keys && x.row == 72579) || (x.kind == Awning && x.row == 20919)) {
            printf("spot %d row %d pos %.2f %.2f %.2f heading %.1f\n",x.kind,x.row,x.p.x,x.p.y,x.p.z,std::atan2(-x.s,x.c)/kDeg);
        }
    }
    float nearest = 1e20f;
    for (auto& x : town.all) if (x.kind == Door && x.window >= 0 && x.citizen < 0 && mix(x.seed)%11) {
        float d = span(x.p-V3{219*B,0,305*B});
        if (d < nearest && std::fabs(paving(x.at(0,0,440))-x.p.y)<140) {
            nearest = d; home = int(&x-town.all.data());
        }
    }
    CHECK(home >= 0);
    h = {}; h.hour = 19;
    auto mark = [&](const Place& x, float along, float away, bool offer) {
        h.p = x.at(along,0,away);
        if (x.kind != Brass) h.p.y = paving(h.p);
        h.yaw = std::atan2(-x.s,x.c);
        walk(); walk(); walk();
        printf("turn %d %d tp %.0f %.0f %.0f 253 %.2f offer %d\n",x.kind,x.row,h.p.x+kX*B,2560-h.p.y,h.p.z+kZ*B,h.yaw/kDeg,
            g.offer < 0 ? -1 : int(town.all[g.offer].kind));
        if (offer) CHECK(g.offer == int(&x-town.all.data()));
    };
    mark(town.all[home],0,440,true);
    mark(town.all[home],0,2280,false);
    for (auto& x : town.all) {
        if (x.kind == Keys && x.row == 72579) {
            for (int k : tune) mark(x,(float(k)-3.5f)*221,0,false);
            CHECK(floorplay.solved == int(&x-town.all.data()));
        }
        if ((x.kind == Awning && x.row == 20919) || x.kind == Walter || x.kind == Swing || x.kind == Round ||
            x.kind == Hammer || x.kind == Slate || (x.kind == Start && !x.row) || (x.kind == Brass && !x.row))
            mark(x,0,x.kind == Brass ? 185.f : 391.f,true);
    }
    Place one{Cover,{},1,0,123}, two = one;
    for (int j = 0; j < 6; ++j) {
        int n = g.sounds;
        ++g.tick; strike(0,one,0); strike(1,two,0);
        CHECK(g.sounds-n == (j ? 0 : 2));
    }
    FloorPlay music;
    CHECK(!music.key(0,1,0) && !music.key(0,2,0) && music.progress == 0);
    for (int i = 0; i < 4; ++i) CHECK(music.key(42,tune[i],i) == (i == 3));
    CHECK(music.solved == 42);
    h.p = q.p; g.her = h;
    for (int wet = 0; wet <= 1; ++wet) for (int j = 0; j < 10; ++j) {
        g.her.rain = float(wet); begin(q,j,j);
        const int first = g.tick, before = g.sounds;
        for (int k = 0; k <= 225; ++k) {
            art.clear(); g.tick = first+k; chain_step();
            if (!j && k==100) CHECK(art.flying==7);
            if (!j && k==138) {
                int cloth=0;
                for (int i=0;i<art.n;++i) if (art.part[i].move==yeargl::LAUNDRY) ++cloth;
                CHECK(cloth>=4);
            }
            if (!j && k==180) CHECK(art.flying==1);
            CHECK(accident.done == (k>=216) && art.n < 384);
        }
        CHECK(accident.last == 4 && g.sounds-before >= 5);
        g.her.p.x += 23000; chain_step(); CHECK(accident.which == -1); g.her.p = q.p;
    }
    discover(); choose(q.p); CHECK(next.id >= 0);
    Kind previous = next.previous;
    choose(q.p); CHECK(next.previous != previous && span(town.all[next.id].p-q.p) <= sq(60*M));
    for (auto& p : town.all) if (p.kind == Start) {
        use_club(int(&p-town.all.data()),p,false);
        g.tick += 1834;
        for (auto& b : town.all) if (b.kind == Brass && b.row == p.row) {
            use_club(int(&b-town.all.data()),b,false);
            CHECK(club.watch < 0 && club.book.times[p.row] == 1834 && valid(club.book));
        }
    }
    for (auto& p : town.all) if (p.kind == Brass) {
        use_club(int(&p-town.all.data()),p,false);
        CHECK(found(p.row) && valid(club.book));
    }
    CHECK(club.book.rubbings == 63);
    ++club.book.elapsed; CHECK(!valid(club.book)); --club.book.elapsed;
    using ClockType = std::chrono::steady_clock;
    auto start = ClockType::now();
    const auto before = allocs;
    int maximum = 0;
    for (int k = 0; k < 30000; ++k) {
        if (k%300 == 0) {
            auto& p = town.all[size_t(k*147)%town.all.size()];
            h.p = p.at(0,0,360); h.yaw = std::atan2(-p.s,p.c); h.wet = float(k%600 != 0);
        }
        h.down = k%60 < 5;
        walk();
        maximum = (std::max)(maximum,art.n);
    }
    auto end = ClockType::now();
    printf("%.3f us/step, %zu allocations, maximum %d parts\n",std::chrono::duration<double,std::micro>(end-start).count()/30000,allocs-before,maximum);
    CHECK(before == allocs && maximum < 384);
    if (fitted) {
        shut();
        File other;
        CHECK(other.load(fitted,why));
        open(other);
        CHECK(town.count > 1000);
        int attached = 0;
        for (const auto& spot : town.all)
            if ((spot.kind == Vane || spot.kind == Find) && spot.home >= 0) ++attached;
        printf("fitted %zu grips, %d finds at matching THNG rows\n",town.count,attached);
        CHECK(attached == int(std::size(presents)));
        for (size_t i = 0; i < town.count; ++i) if (town.holds[i].kind == 7) {
            g.her.grip = {7,int(i),55,true,false};
            int before_ = g.sounds;
            grip_step(); CHECK(g.sounds-before_ >= 2);
        }
        int lines=0;
        for (const auto& spot : town.all) if (spot.kind==Laundry) ++lines;
        CHECK(lines>=22);
        std::vector<yearplace::Rope> runs={{{101000,1900,171000},{104000,1900,171000}}};
        clotheslines(runs); season.read();
        CHECK(season.index.size()==1 && out_to_dry(town.all[season.index[0]]));
        clotheslines({}); season.read();
        CHECK(!out_to_dry(town.all[season.index[0]]));
        g={}; g.tick=350; h={}; h.busy=true;
        hook::link().selected=true;
        int hooked=0;
        for (Kind kind : {Sign,Awning,Laundry,Rope,Bell,Vane,Aerial}) {
            bool offered=false;
            for (int id=0;id<int(town.all.size());++id) {
                const Place& spot=town.all[id];
                Fitting fit;
                if (spot.kind!=kind || !fitting(spot,fit) || caught(fit.centre)!=id) continue;
                h.p=spot.p; h.tug=-1;
                hook::sought=streetId+id; hook::offers=0;
                street_hook(h);
                CHECK(hook::offers && hook::link().bite);
                hook::tugId=hook::sought;
                const auto at=fit.centre;
                hook::link().bite(hook::Street,hook::sought,at.x+kX*B,2560-at.y,at.z+kZ*B);
                street_hook(h);
                CHECK(h.tug==id && hook::tugId<0);
                walk();
                CHECK(house.active==id && house.at==g.tick);
                h.tug=-1; street_hook(h); CHECK(h.tug<0);
                hook::link().bite(0,-1,at.x+kX*B,2560-at.y,at.z+kZ*B);
                street_hook(h); CHECK(h.tug==id);
                h.tug=-1;
                offered=true; ++hooked; break;
            }
            printf("fitting %d offered %d\n",int(kind),int(offered));
            CHECK(offered);
        }
        Remarks r;
        g.her.grip.height=240; g.tick=g.until+1; club.book.heard=0;
        r.update(true,false,false,false,false);
        CHECK(club.book.heard==8);
        for (unsigned mask : {9u,11u,15u}) {
            g.tick=g.until+1;
            unsigned was=club.book.heard;
            for (int i=0;i<6300;++i) r.update(true,true,true,true,false);
            CHECK(club.book.heard==was);
            r.update(true,true,true,true,false);
            CHECK(club.book.heard==mask);
        }
        r.hush=0; g.tick=g.until+1;
        r.update(true,true,true,true,false);
        CHECK(g.until<g.tick && !r.hush);
        save_club(); CHECK(valid(club.book));
        printf("%d hook responses, %d fitted lines, calendar and four one-time captions OK\n",hooked,lines);
        g.her={}; h.busy=false;
        auto warm=allocs;
        auto t0=ClockType::now();
        for (int j=0;j<30000;++j) {
            if (!(j%300)) h.p=town.all[size_t(j*147)%town.all.size()].p;
            h.down=j%60<5;
            street_hook(h); walk();
            maximum=(std::max)(maximum,art.n);
        }
        auto elapsed=ClockType::now()-t0;
        printf("fitted with hook selected %.3f us/step, %zu allocations, maximum %d parts\n",
               std::chrono::duration<double,std::micro>(elapsed).count()/30000,allocs-warm,maximum);
        CHECK(allocs==warm && maximum<384);
        hook::link().selected=false;
        shut();
    }
    printf("ALL PASS\n");
    shut();
}
} } }
int wmain(int argc, wchar_t** argv) {
    trmod::city::playground::run(argc > 1 ? argv[1] : L"../data_next",argc > 2 ? argv[2] : nullptr);
    return 0;
}
