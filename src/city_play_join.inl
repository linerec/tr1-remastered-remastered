#ifndef CITY_PLAY_TEST
void draw(const int* models, std::vector<yeargl::Item>& items, std::vector<yeargl::Glow>& lights,
          std::vector<Moving>& props, std::vector<Person>& folk) {
    render(models,items,lights,props,folk);
}
#endif
namespace {
// The hook offers point targets in level coordinates. A bite on an ordinary
// climbing edge can catch the same object, particularly a long sloping line.
struct Bite { int id=-1; V3 p; bool pending=false; } bite;
constexpr int streetId = 6000000, temporary = 1000000;
struct Fitting { V3 centre; float half, slope, tolerance; };
bool fitting(const Place& q,Fitting& out) {
    switch (q.kind) {
    case Sign: out={q.at(0,1440,0),0,0,340}; break;
    case Awning: out={q.at(0,1150,0),q.wide*.45f,0,340}; break;
    case Bell: out={q.at(278,804,0),0,0,235}; break;
    case Rope: out={q.at(0,680,0),0,0,165}; break;
    case Vane: out={q.at(0,q.home<0 ? 842.f : 620.f,0),0,0,390}; break;
    case Aerial: out={q.at(0,620,0),0,0,520}; break;
    case Laundry:
        if (!out_to_dry(q)) return false;
        out={q.at(0,q.home==2 ? -130.f : q.home==1 ? -82.f : -q.wide*.0095f,0),q.wide*.5f,float(q.window)*.01f,190};
        break;
    default: return false;
    }
    return true;
}
int caught(V3 p) {
    int chosen=-1;
    float best=1;
    auto match=[&](int i,const Place& q) {
        Fitting f;
        if (!fitting(q,f)) return;
        auto d=q.local(p)-q.local(f.centre);
        float along=std::clamp(d.x,-f.half,f.half);
        d.x-=along; d.y-=along*f.slope;
        if (q.kind==Laundry && f.half>0) d.y-=q.home ? (q.p.y-f.centre.y)*sq(along/f.half) : .019f*std::abs(along);
        if (q.kind==Rope) d.y-=std::clamp(d.y,-230.f,3370.f);
        float cost=dot(d,d)/sq(f.tolerance);
        if (cost<best) { chosen=i; best=cost; }
    };
    town.around(p,5600,match);
    Place line;
    if (running_line(line)) match(temporary,line);
    return chosen;
}
#if defined(PLAY_GAME) || defined(CITY_PLAY_TEST)
void street_hook(Her& h) {
    auto& link=hook::link();
    link.bite=[](int kind,int id,float x,float y,float z) {
        bite={kind==hook::Street ? id-streetId : -1,{x-kX*B,2560-y,z-kZ*B},true};
    };
    if (!g.tick) bite={};
    if (bite.pending) {
        int id=bite.id;
        if (id>=0 && hook::pulled(hook::Street,streetId+id)) h.tug=id;
        else h.tug=caught(bite.p);
        if (h.tug<0) replies::strike(bite.p); // JOY bots
        if (h.tug==temporary) {
            Place line;
            if (running_line(line)) { accident.running=g.tick+1; sound("hit_cloth",line.p); }
            h.tug=-1;
        }
        bite={};
    }
    if (!link.selected.load(std::memory_order_relaxed)) return;
    auto offer=[&](int i,const Place& q) {
        if (q.kind<Awning || q.kind>Aerial) return;
        Fitting f;
        if (!fitting(q,f) || std::abs(f.centre.y-h.p.y)>14200) return;
        const int steps=int(f.half/570+.5f);
        for (int j=-steps;j<=steps;++j) {
            float x=steps ? float(j)*f.half/float(steps) : 0;
            V3 p=f.centre+V3{q.c*x,f.slope*x,q.s*x};
            if (q.kind==Laundry && f.half>0)
                p.y+=q.home ? (q.p.y-f.centre.y)*sq(x/f.half) : .019f*std::abs(x);
            hook::fitting(hook::Street,streetId+i,p.x+kX*B,2560-p.y,p.z+kZ*B);
        }
    };
    Place line;
    if (running_line(line)) offer(temporary,line);
    // The launcher has 128 extra slots. Give the nearby fittings first claim.
    town.around(h.p,5800,offer);
    town.around(h.p,17800,[&](int i,const Place& q) {
        if (span(q.p-h.p)>sq(5800)) offer(i,q);
    });
}
#endif
struct Remarks {
    int hush=0;
    bool witness=false;
    void update(bool held,bool roof,bool slip,bool rain,bool busy) {
        bool seen=witness; witness=false;
        if (hush>0) { --hush; return; }
        if (busy || g.tick<g.until) return;
        const bool event[]={slip,roof,held && rain,held && (seen || g.her.grip.height>120)};
        for (unsigned i=0;i<4;++i) if (event[i] && !(club.book.heard&(1u<<i))) {
            say(climb_lines[i],128,{L"Below",L"\uc544\ub798\uce35"});
            club.book.heard|=1u<<i; club.dirty=true;
            hush=30*210;
            break;
        }
    }
} remarks;
} // namespace
#ifdef PLAY_GAME
void step(uint8_t* item, const float at[3], float yaw, bool busy) {
    const auto* f = file();
    if (!f) return;
    if (town.file != f) open(*f);
    const auto air = weather::effective(daylight::clock_ticks().load(std::memory_order_relaxed));
    const uint32_t flags = raw_input_flags();
    auto* info = tr1::lara_info();
    const auto word = [](uint8_t* p, unsigned k) { return *reinterpret_cast<int16_t*>(p+k); };
    RoomOffer room;
    Her h;
    h.p = {at[0],at[1],at[2]}; h.yaw = yaw;
    h.hour = year::hour(); h.day = year::today(); h.wet = air.wet; h.rain = air.rate;
    h.busy = busy || rooms_here() >= 0 || rooms_offers(&room,1) || !info || word(item,tr1::ITEM_HITPOINTS) <= 0 ||
        word(info,tr1::INFO_GUN_STATUS) || word(info,tr1::INFO_WATER_STATUS) || input_gate_active() || quest_scene_on();
    h.down = (flags & (tr1::IN_ACTION_CLASSIC|tr1::IN_ACTION_MODERN)) || (!cfg_testing() && game_focused() && (GetAsyncKeyState('E') & 0x8000));
    h.look = (flags & tr1::IN_LOOK) != 0;
    h.air = (word(item,tr1::ITEM_FLAGS)&tr1::ITEM_AIRBORNE) != 0;
    h.grip = grip; grip = {};
#ifdef PLAY_CLIMB
    season.read();
    street_hook(h);
    climb::remarks([](uint32_t,const char* key) {
        if (!std::strcmp(key,"climb")) remarks.witness=true;
    });
    const auto now = climb::now();
    const auto pulls = unsigned(now.pulls);
    h.grip.pull |= pulls > house.pulls;
    house.pulls = pulls;
    if (h.grip.row < 0) {
        h.grip.row = h.grip.pull ? int(now.rope) : int(now.row);
        h.grip.kind = int(now.kind);
        h.grip.height = float(now.height);
    }
#endif
    tick(h);
#ifdef PLAY_CLIMB
    remarks.update(now.kind>=0 && now.kind!=climb::Beam,now.roof>=0,now.slipping,h.rain>.05f,h.busy);
#endif
    auto& a = floorplay;
    if (a.launch && !h.busy && !h.air && word(item,tr1::ITEM_STATE) <= tr1::ST_STOP) {
        auto* anim = *reinterpret_cast<uint8_t**>(g_base+tr1::RVA_ANIMS_PTR);
        if (anim) {
            *reinterpret_cast<int16_t*>(item+tr1::ITEM_FRAME) = word(anim,tr1::ANIM_FALL_FORWARD*tr1::ANIM_STRIDE+tr1::ANIM_FIRST_FRAME);
            *reinterpret_cast<int16_t*>(item+tr1::ITEM_ANIM) = tr1::ANIM_FALL_FORWARD;
            *reinterpret_cast<int16_t*>(item+tr1::ITEM_STATE) = *reinterpret_cast<int16_t*>(item+tr1::ITEM_GOAL) = tr1::ST_FORWARD_JUMP;
            *reinterpret_cast<uint16_t*>(item+tr1::ITEM_FLAGS) |= tr1::ITEM_AIRBORNE;
            *reinterpret_cast<int16_t*>(item+tr1::ITEM_FALL_SPEED) = -84;
            *reinterpret_cast<int16_t*>(item+tr1::ITEM_SPEED) = 41;
            *reinterpret_cast<int16_t*>(g_base+tr1::RVA_MOVE_ANGLE) = word(item,tr1::ITEM_ROT_Y);
        }
    }
    a.launch = false;
    if (a.seat >= 0 && !h.busy && !h.air) city::bench::sit(seat_of(town.all[a.seat]),item); // JOY bench
    a.seat = -1;
    if (a.ride >= 0) {
        if ((flags & (15u|tr1::IN_JUMP)) || h.busy || h.air) a.ride = -1;
        else {
            cityphys::Walk w;
            std::copy_n(at,3,w.from);
            w.to[0] = a.carry.x; w.to[1] = a.carry.y; w.to[2] = a.carry.z;
            const auto s = cityphys::slide(w);
            if (s.stuck || s.over < a.carry.y+762 || s.done < .7f) a.ride = -1;
            else {
                *reinterpret_cast<int32_t*>(item+tr1::ITEM_POS_X) = int32_t(std::lround(s.pos[0]+kX*B));
                *reinterpret_cast<int32_t*>(item+tr1::ITEM_POS_Z) = int32_t(std::lround(s.pos[2]+kZ*B));
                *reinterpret_cast<int32_t*>(item+tr1::ITEM_POS_Y) = int32_t(std::lround(2560-a.carry.y));
                *reinterpret_cast<int16_t*>(item+tr1::ITEM_ROT_Y) += int16_t(a.turn*(65536/(2*pi)));
            }
        }
    }
    const bool ko = quest_in_korean();
    gaps::step(at,town.floor(h.p),!h.air && h.grip.kind<0,busy || rooms_here()>=0 || quest_scene_on(),
               h.busy || g.tick<g.until,ko); // JOY lines
    if (!h.busy && g.offer >= 0 && g.hint.en[0]) {
        static hud::Hints hints(1);
        hints[0].first = L"{use}";
        hints[0].second = ko ? g.hint.ko : g.hint.en;
        hud::keys_for(hud::Room,hints);
    }
    if (!h.busy && g.tick < g.until) {
        static hud::Said said;
        said.who = ko ? g.speaker.ko : g.speaker.en;
        said.words = ko ? g.words.ko : g.words.en;
        hud::say(hud::Room,said);
    }
}
#endif
#ifdef CITY_PLAY_VIEW
void preview(const char* name, int frame, const View& v, int row) {
    const File* f = file();
    if (!f) return;
    if (town.file != f) open(*f);
    const auto is = [&](const char* a){ return !std::strcmp(a,name); };
    if (is("off")) { art.clear(); publish(); return; }
    int test = -1;
    for (int i = 0; i < 10; ++i) if (is(tricks[i].name)) test = i;
    Kind kind = is("cover") ? Cover : is("pool") ? Pool : is("basket") ? Lamp : is("line") ? Laundry : is("door") || is("window") || is("peek") ? Door : is("roof") ? Glass : is("flue") ? Pot : is("keys") ? Keys : is("park") ? Swing :
        is("walter") ? Walter : is("fountain") ? Jet : is("slate") ? Slate : is("bells") ? Rope : Awning;
    int id = -1;
    float best = 1e25f;
    V3 eye{v.rows[3],-v.rows[7],v.rows[11]};
    for (const Place& p : town.all) if (p.kind == kind && (row < 0 || row == p.row) && (kind != Door || p.window >= 0)) {
        V3 d = p.p-eye;
        float score = dot(d,d);
        if (score < best) { best = score; id = int(&p-town.all.data()); }
    }
    if (id < 0) return;
    Place& q = town.all[id];
    Her h;
    h.p = q.at(0,0,kind == Swing ? 80.f : 390.f); h.hour = v.hour; h.day = v.day; h.rain = v.rain; h.wet = v.wet;
    g = {}; g.tick = 360; g.her = h;
    lens = {}; floorplay = {}; house = {}; accident.which = -1; next = {}; next.due = 99999;
    if (test >= 0) begin(q,test,0);
    if (kind == Awning || kind == Laundry) use_house(id,q,false);
    if (kind==Laundry) h.p=q.p;
    if (kind == Door) {
        ring(id,q,false,false);
        g.visit.then = is("window") ? Window : Light; g.visit.delay = 21;
    }
    if (is("peek") || is("roof") || is("flue")) peek(id);
    if (kind == Swing) use_ground(id,q,false);
    if (kind == Keys) { floorplay.solved = id; floorplay.opened = g.tick; }
    if (kind==Pool || kind==Cover) {
        h.p=q.p;
        floorplay.last=id;
        floorplay.water=q.p; floorplay.struck=g.tick; if (kind==Pool) floorplay.splash=g.tick; h.busy=true;
    }
    g.tick += frame;
    tick(h);
    if (is("basket")) {
        block(q,125,1330,0,250,14,14,0x20282A);
        put(frame>100 ? BASKET_FAR : BASKET_,q.at(250,1330,0),face(q),0xFFFFFF,0,yeargl::SWING);
        art.part[art.n-1].loose=.27f;
        publish();
    }
}
#endif
