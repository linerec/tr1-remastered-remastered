// Inside quest.cpp, simulation thread only. The companion owns the mapping and the
// opt-in lifetime. No background process, file, HTTP client or key is started by TRR.
namespace cityTalk { void exchange(residents::Packet&); }     // city_talk.inl
namespace townEdit { bool neighbour(int item); }              // town_editor.inl: an open talk with him, if a model can hold one
namespace life {
using namespace residents;
struct Resident {
    uint32_t revision = 0;
    Event event = Arrival;
    Plan plan{};
    bool present = false, answered = false, speaking = false;
    uint32_t lastStage = 0, reply = 0;
    int nextSpeech = 0, repeatAfter = 0;
};
struct Session {
    uint32_t session = 0, owner = 0;
    int ticks = 0, next = 0, until = 0, silent = 0, speaker = -1, focus = -1;
    Resident actors[street::capacity];
};
Session live;
std::wstring displayName(int i){
    if(live.owner && i>=0 && i<street::capacity){
        auto& r=live.actors[i];
        if(r.present && r.answered && r.plan.name[0])return widen(r.plan.name);
    }
    return {};
}
Question question{};
int deadline=0;
void cancel_question(){question={};deadline=0;}
void send_question(int i,const std::wstring& text){
    static unsigned next=0;
    question.serial=0x80000000u | ++next;
    question.item=unsigned(i);
    question.revision=live.actors[i].revision;
    set_wstr(question.text,242,text);
    deadline=live.ticks+600;
    live.next=live.ticks;
}

void clear_caption() {
    live.speaker = -1;
    live.until = 0;
    if (g_ui.ambient[0]) {
        g_ui.ambient[0] = g_ui.resident[0] = 0;
        ui_dirty();
    }
}
void reset() {
    cancel_question();
    clear_caption();
    static uint32_t session = GetTickCount() ^ GetCurrentProcessId();
    live.owner = 0;
    live.focus = -1;
    live.session = ++session;
    live.ticks = live.next = live.until = live.silent = 0;
    for (auto& r : live.actors) r = {};
}
void recycle_driver(int item) {
    if (live.speaker == item) clear_caption();
    if (live.focus == item) live.focus = -1;
    auto& r = live.actors[item];
    borough::day.people[item]={};
    const auto revision = r.revision + 1;
    r = {};
    r.revision = revision; // Replies for an earlier use of the same item must expire.
}
const Plan* plan(int item) {
    if (!live.owner || item < 0 || item >= street::capacity) return nullptr;
    const auto& p = live.actors[item].plan;
    return p.session == live.session && p.revision == live.actors[item].revision && p.id[0] ? &p : nullptr;
}
void event(int item, Event cause) {
    if (item < 0 || item >= street::capacity) return;
    if(cause==Hit)borough::journal::personal(item,neighbours::Hurt);
    auto& r = live.actors[item];
    r.event = cause;
    ++r.revision;
    r.plan = {};
    r.answered = false;
    r.speaking = false;
    r.nextSpeech = r.repeatAfter = live.ticks;
    if (live.speaker == item || cause == Greeting) clear_caption();
}
bool rest(int item, bool close) {
    auto p = plan(item);
    return p && (p->activity == Rest || (close && p->activity == Observe) || live.speaker == item);
}
int pace_for(int item, int speed) {
    auto p = plan(item);
    return p ? pace(*p,speed) : speed;
}
bool utf8(const char* text) {
    return MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,text,-1,nullptr,0) > 0;
}

// The two sides only copy plain records under the lock. Failure to acquire never delays a frame.
struct Channel {
    HANDLE mutex = nullptr, handle = nullptr;
    Packet* packet = nullptr;
    bool locked = false;
    bool open() {
        mutex = OpenMutexW(SYNCHRONIZE | MUTEX_MODIFY_STATE,FALSE,L"Local\\TRR.Home.World.v8.lock");
        if (!mutex) return false;
        DWORD r = WaitForSingleObject(mutex,0);
        locked = r == WAIT_OBJECT_0 || r == WAIT_ABANDONED;
        if (r != WAIT_OBJECT_0) return false;
        handle = OpenFileMappingW(FILE_MAP_WRITE,FALSE,L"Local\\TRR.Home.World.v8");
        if (handle) packet = static_cast<Packet*>(MapViewOfFile(handle,FILE_MAP_WRITE,0,0,sizeof(Packet)));
        return packet && fresh(packet->header,GetTickCount());
    }
    ~Channel() {
        if (packet) UnmapViewOfFile(packet);
        if (handle) CloseHandle(handle);
        if (locked) ReleaseMutex(mutex);
        if (mutex) CloseHandle(mutex);
    }
};

// Expose only the currently true phases. Include language and text in the
// stamp so a translation change or script reload invalidates an old answer.
void active_quests(const std::string& npc,QuestCard (&out)[3]){
    int n=0;
    for(const auto& m:g_script.topics){
        if(m.npc!=npc || n>=3)continue;
        const int p=current_phase(m,g_sess.level,GameWorld{});
        if(p<0)continue;
        auto& c=out[n++];
        const auto& a=m.phases[p];
        strcpy_s(c.topic,m.id.c_str());
        strcpy_s(c.type,m.type.c_str());
        strcpy_s(c.phase,a.id.c_str());
        set_wstr(c.cue,136,m.cue);
        for(int k=0;k<3;++k)set_wstr(c.line[k],96,a.line[k]);
        uint32_t tag=2166136261u;
        for(auto ch:g_lang)if(ch)tag=(tag^ch)*16777619u;
        auto bytes=reinterpret_cast<const unsigned char*>(&c);
        for(size_t j=sizeof(c.stamp);j<sizeof(c);++j)tag=(tag^bytes[j])*16777619u;
        c.stamp=tag?tag:1;
    }
}
bool current_answer(const Plan& p,const QuestCard (&cards)[3]){
    if(!p.questStamp)return true;
    for(const auto& card:cards)if(card.stamp==p.questStamp)return true;
    return false;
}

void collect(uint8_t* lara, Packet& data) {
    Header& h = data.header;
    h.session = live.session;
    h.ticks = borough::day.ticks;
    h.count = 0;
    for (int j=0; j<7 && g_lang[j]; ++j) h.lang[j] = static_cast<char>(g_lang[j]);
    auto a = street_pose(lara);
    for (size_t k=0; k<g_npc.size(); ++k) {
        const auto& r = g_npc[k];
        const auto& d = g_script.npcs[k];
        int i = r.item;
        if (!street::person(i) || d.guest || d.id.size() >= sizeof(Sample::id)) continue;
        auto it = item_at(i);
        if (at<int16_t>(it,tr1::ITEM_OBJECT) != street::state().slots[i].oid ||
            (at<uint16_t>(it,tr1::ITEM_FLAGS)&tr1::ITEM_STATUS_MASK) == tr1::ITEM_STATUS_MASK) continue;
        auto b = street_pose(it);
        float dx = b.x-a.x, dz = b.z-a.z;
        if (std::fabs(b.y-a.y)>720 || dx*dx+dz*dz > 6144*6144) continue;
        uint32_t distance = uint32_t(std::hypot(dx,dz));
        uint32_t n = 0;
        while (n<h.count && data.people[n].distance <= distance) ++n;
        if (n>=capacity) continue;
        if (h.count < capacity) ++h.count;
        for (uint32_t j=h.count-1; j>n; --j) data.people[j] = data.people[j-1];
        auto& s = data.people[n];
        const auto& who = live.actors[i];
        s = {};
        memcpy(s.id,d.id.c_str(),d.id.size());
        s.item = i;
        s.room = at<int16_t>(it,tr1::ITEM_ROOM);
        s.distance = distance;
        s.revision = who.revision;
        s.event = who.event;
        s.hp = bodies[i].hp;
        const auto& card=borough::day.people[i];
        s.duty=card.today.duty;s.destination=card.stop;s.departure=card.today.until;s.phase=card.phase;
        borough::journal::publish(i,s.memory);
        if(distance<=2900 && spar_clear(lara,it,true))s.flags|=4;
        s.state = bodies[i].down ? 6u : uint32_t(bodies[i].mind.mood);
        if(d.route.size()>=2 && d.anim_walk>=0){
            s.flags|=1;
            if(d.id.rfind("wb_pedestrian_",0)==0){
                const auto& a0=d.route.front();const auto& a1=d.route.back();
                // Public street type only. Never put game coordinates into a plan.
                const bool river=a0.z>=128 && a0.z<=152;
                const unsigned zone=river?2u:(a0.x>=166 && a1.x>=166)?3u:1u;
                s.flags|=zone<<3;
            }
        }
        if (i == live.focus) s.flags |= 2u;
    }
    for (uint32_t j=0; j<h.count; ++j) {
        auto& s=data.people[j];
        s.neighbours=h.count-1;
        active_quests(s.id,data.quests[j]);
        namespace books=borough::journal;
        if(books::active[s.item] && books::key(s.item)){
            auto& social=data.social[j];
            const auto& b=*books::bound[s.item];
            if(auto n=b.newest([](const neighbours::Note& e){return e.kind==neighbours::Report;})){
                social.minute=n->when;
                social.reportTalks=n->reviews;
                strncpy_s(social.teller,books::identity(n->teller).c_str(),_TRUNCATE);
                strncpy_s(social.origin,books::identity(n->origin).c_str(),_TRUNCATE);
                strncpy_s(social.subject,books::identity(n->subject).c_str(),_TRUNCATE);
            }
            if(auto n=b.newest([](const neighbours::Note& e){return e.firstHand();})){
                social.priorIncidents=n->repeats;
                social.incidentTalks=n->reviews;
            }
            social.vague=b.fadedMask();
            if(auto f=b.faded(neighbours::Report)){
                strncpy_s(social.oldTeller,books::identity(f->teller).c_str(),_TRUNCATE);
                strncpy_s(social.oldOrigin,books::identity(f->origin).c_str(),_TRUNCATE);
            }
            if(auto n=b.personal()){
                social.lastContact=n->when;
                social.encounter=n->kind;
            }
            if(auto tie=b.latest()){
                strncpy_s(social.contact,books::identity(tie->other).c_str(),_TRUNCATE);
                social.affinity=tie->score;
                if(auto n=b.newest([&](const neighbours::Note& e){return e.subject==tie->other && e.kind>=neighbours::Conversation;}))
                    social.event=n->kind;
            }
            if(b.date.peer){
                strncpy_s(social.partner,books::identity(b.date.peer).c_str(),_TRUNCATE);
                social.due=b.date.due;
            }
        }
        s.current=bodies[s.item].routine.active;
        s.available=habits::offered(int(s.item),lara);
    }
}

// The companion's own small status block (bridge.py Status): read only, never locked, never written here.
struct AiStatus { uint32_t magic, state, tick, lines; char label[16]; };
static_assert(sizeof(AiStatus) == 32, "bridge.py STATUS");
uint32_t g_ai_lines = 0;
std::atomic<int> g_ai_show{-1};          // [residents] ai_indicator (the Lara's Home panel changes it)
std::atomic<int> g_ai_state{0};          // as last read, for the panel
std::atomic<uint32_t> g_ai_lines_now{0};  // the AI lines the companion has written this run, for the panel
std::mutex g_ai_label_mx;
wchar_t g_ai_label_now[20] = L"";
void ai_mark(bool home) {
    int show = g_ai_show.load();
    if (show < 0) g_ai_show = show = cfg_int(L"residents", L"ai_indicator", 2);
    AiStatus s{};
    if (home) {   // (read with the mark off too: the AI panel shows it)
        if (HANDLE h = OpenFileMappingW(FILE_MAP_READ, FALSE, L"Local\\TRR.Home.World.v8.status")) {
            if (void* v = MapViewOfFile(h, FILE_MAP_READ, 0, 0, sizeof s)) { memcpy(&s, v, sizeof s); UnmapViewOfFile(v); }
            CloseHandle(h);
        }
    }
    int state = 0;
    if (s.magic == magic && s.state >= 1 && s.state <= 3 && GetTickCount() - s.tick < 4000) state = int(s.state);
    wchar_t label[20]{};
    for (int i = 0; i < 15 && s.label[i] >= 32 && s.label[i] < 127; ++i) label[i] = wchar_t(s.label[i]);
    g_ai_state = state;
    g_ai_lines_now = state ? s.lines : 0;
    {
        std::lock_guard<std::mutex> lk(g_ai_label_mx);
        wcscpy_s(g_ai_label_now, label);
    }
    const ULONGLONG now = GetTickCount64();
    bool dirty = false;
    if (state != g_ui.ai || wcscmp(label, g_ui.ai_label) || show != g_ui.ai_show) {
        // Answering and back is not news: the label comes up only when a companion arrives, leaves or changes.
        if ((state >= 2) != (g_ui.ai >= 2) || (state == 0) != (g_ui.ai == 0) || wcscmp(label, g_ui.ai_label)) g_ui.ai_ms = now;
        if (state != g_ui.ai) log("world: companion status %d (%ls)", state, label);
        g_ui.ai = state; g_ui.ai_show = show;
        wcscpy_s(g_ui.ai_label, label);
        dirty = true;
    }
    if (state && s.lines != g_ai_lines) { g_ai_lines = s.lines; if (g_ui.ambient[0]) { g_ui.ai_line = true; dirty = true; } }
    if (!g_ui.ambient[0] && g_ui.ai_line) { g_ui.ai_line = false; dirty = true; }
    static bool shown = false;      // one repaint when the label's few seconds are over
    const bool up = g_ui.ai_ms && now - g_ui.ai_ms < 6000;
    if (up != shown) { shown = up; dirty = true; }
    if (dirty) ui_dirty();
}

void poll(uint8_t* lara) {
    static uint32_t ai_tick = 0;
    const bool home = g_sess.level == 0;
    if (!home || ++ai_tick % 8 == 0) ai_mark(home);
    if (g_sess.level != 0 || !street::state().ready) {
        if (live.owner) reset();
        return;
    }
    ++live.ticks;
    if (live.ticks < live.next) return;
    live.next = live.ticks + (live.owner ? 9 : 45);
    if (!live.owner) {
        Channel probe;
        if (!probe.open()) return;
    }
    Packet snap{};
    collect(lara,snap);
    bool connected = false;
    {
        Channel c;
        if (c.open()) {
            auto& p = *c.packet;
            snap.header.owner = p.header.owner;
            if (live.owner == p.header.owner && p.header.session == live.session)
                memcpy(snap.plans,p.plans,sizeof(snap.plans));
            p.header.session = snap.header.session;
            p.header.ticks = snap.header.ticks;
            p.header.count = g_scene.on || g_run.on || bike_riding() ? 0 : snap.header.count;
            memcpy(p.header.lang,snap.header.lang,sizeof(p.header.lang));
            memcpy(p.people,snap.people,sizeof(p.people));
            memcpy(p.lines,borough::day.lines,sizeof(p.lines));
            memcpy(p.social,snap.social,sizeof(p.social));
            memcpy(p.quests,snap.quests,sizeof(p.quests));
            p.question=(live.owner==p.header.owner && p.header.count)?question:Question{};
            cityTalk::exchange(p);
            connected = true;
        } else if (c.mutex && !c.locked) {
            // Retry a busy writer. A stalled process cannot retain control indefinitely.
            if (live.owner && live.ticks-live.silent < 80) { live.next=live.ticks+1; return; }
        }
    }
    if (!connected || (live.owner && live.owner != snap.header.owner)) {
        if (live.owner) { log("world: companion disconnected"); reset(); }
        return;
    }
    if (!live.owner) log("world: companion active in Home");
    live.owner = snap.header.owner;
    live.next = live.ticks+9;
    live.silent = live.ticks;
    for (auto& r : live.actors) r.present = false;
    for (uint32_t n=0; n<snap.header.count; ++n) {
        const auto& s = snap.people[n];
        auto& r = live.actors[s.item];
        r.present = true;
        bool ok = false;
        for (const auto& p : snap.plans) {
            if (!accepts(p,live.session,s.id,s.item,r.revision) || !utf8(p.name) || !utf8(p.line)) continue;
            if(!current_answer(p,snap.quests[n]))continue;
            if((p.reply & 0x80000000u) && p.reply!=question.serial && p.reply!=r.reply)continue;
            if (!r.answered || p.stage != r.lastStage || (p.reply && r.reply!=p.reply)) {
                r.speaking = false;
                if (r.lastStage != p.stage) r.repeatAfter = 0;
                r.lastStage = p.stage;
                if (cfg_testing()) log("world: %s event %u stage %u activity %u mood %u",s.id,s.event,p.stage,p.activity,p.mood);
            }
            r.answered = true;
            r.plan = p;
            // Invalid actions cannot invalidate an otherwise valid schedule or line.
            if(!(s.available & daily::bit(p.action)))r.plan.action=0;
            ok = true;
            break;
        }
        if (!ok) { r.plan = {}; r.answered = false; }
    }
    for (auto& r : live.actors) if (!r.present && r.plan.id[0]) {
        r.plan = {};
        r.answered = r.speaking = false;
    }
}

bool quiet_actor(int i) {
    return i >= 0 && i < street::capacity && !bodies[i].down && bodies[i].mind.mood == spar::Calm;
}
int nearby_person(uint8_t* lara, bool request) {
    if (!live.owner) return -1;
    int best = -1;
    float range = request ? 1600.f : 2360.f;
    auto a = street_pose(lara);
    for (const auto& npc : g_npc) {
        int i = npc.item;
        if(!request && quiet_actor(i) && plan(i) && plan(i)->reply && plan(i)->reply!=live.actors[i].reply){
            auto pos=street_pose(item_at(i));
            if(std::hypot(pos.x-a.x,pos.z-a.z)<=2900 && !borough::inside(i) && spar_clear(lara,item_at(i),true))return i;
        }
        if (live.focus >= 0 && live.focus != i) continue;
        if (!plan(i) || !quiet_actor(i) || npc.walking || npc.turning) continue;
        auto& r = live.actors[i];
        if(!request && (r.plan.reply || r.speaking || live.ticks<r.nextSpeech || live.ticks<r.repeatAfter ||
                       bodies[i].routine.peer>=0))continue;
        auto b = street_pose(item_at(i));
        float d = std::hypot(b.x-a.x,b.z-a.z);
        auto local = street::relative(a,b.x,b.z);
        if (d >= range || std::fabs(b.y-a.y)>350 || (request && local.v < d*.43f) || !spar_clear(lara,item_at(i),true)) continue;
        best = i;
        range = d;
    }
    return best;
}
void offer(uint8_t* lara, bool act, std::wstring& prompt) {
    int i = nearby_person(lara,true);
    if (i < 0) return;
    live.focus = i;
    auto& r = live.actors[i];
    prompt = talk_prompt(g_script,widen(r.plan.name));
    if (act && townEdit::neighbour(i)) {prompt.clear();return;}
    if (act && (r.event != Greeting || live.ticks >= r.nextSpeech)) event(i,Greeting);
}
void speak(uint8_t* lara) {
    int best = nearby_person(lara,false);
    if (best < 0) return;
    auto& r = live.actors[best];
    if(r.plan.questStamp){
        QuestCard cards[3]{};
        active_quests(r.plan.id,cards);
        if(!current_answer(r.plan,cards)){r.plan={};r.answered=false;return;}
    }
    const bool direct=r.plan.reply || r.event==Greeting;
    if(r.event==Greeting)r.event=Arrival;
    if(!direct){
        borough::record(best,borough::name(best),widen(r.plan.line));
        r.speaking=true;r.nextSpeech=live.ticks+240;r.repeatAfter=live.ticks+1800;
        live.until=live.ticks+93;
        return;
    }
    if(r.plan.reply)r.reply=r.plan.reply;
    if(r.plan.reply){
        borough::journal::discuss(best,r.plan.discussedKind,r.plan.discussedMinute);
        borough::journal::personal(best,neighbours::Spoke);
    }
    if(question.serial && r.plan.reply==question.serial)cancel_question();
    if(cfg_testing() && r.plan.reply)log("town: direct reply %u item %d",r.reply,best);
    set_wstr(g_ui.resident,48,widen(r.plan.name));
    set_wstr(g_ui.ambient,192,widen(r.plan.line));
    live.speaker = best;
    live.until = live.ticks + 142;
    r.speaking = true;
    r.nextSpeech = live.ticks + 240;
    r.repeatAfter = live.ticks + 1800;
    ui_dirty();
    if (cfg_testing()) log("world: subtitle %s event %u",r.plan.id,unsigned(r.event));
}

void captions(uint8_t* lara, bool available) {
    if (!live.owner) return;
    if (!available || g_scene.on || g_run.on || bike_riding() || !lara_free(lara) ||
        g_ui.box) {
        clear_caption();
        return;
    }
    if (live.speaker >= 0) {
        int i = live.speaker;
        auto a = street_pose(lara), b = street_pose(item_at(i));
        if (!plan(i) || !quiet_actor(i) ||
            std::hypot(a.x-b.x,a.z-b.z)>3100 || live.ticks>=live.until)
            clear_caption();
        return;
    }
    bool waiting=false;
    for(const auto& r:live.actors)if(r.present && r.plan.reply && r.reply!=r.plan.reply){waiting=true;break;}
    if (waiting || live.ticks>=live.until) speak(lara);
}
} // namespace life
