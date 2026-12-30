// Room actions use the existing offer, reach and action-key machinery.
// Keep the original plans intact for the renderer and the other room games.
namespace {
namespace lt = lasttrain;
namespace beacon {
constexpr int window = 10;                         // Old Dock, at the long table in the window
std::vector<Plan> plans;
std::vector<Use> actions;
int high = -1, dock = -1, hall = -1, pressroom = -1;
V3 archive_at;
struct Conversation { int room = -1, next = 0, left = 0; } spoken;
void install(size_t& count) {
    high = dock = hall = pressroom = -1;
    spoken = {};
    if (!count) return;
    actions.assign(g.use,g.use+count);
    plans.resize(g.room.size());
    for (int i=0; i<int(g.room.size()); ++i) {
        auto& r=g.room[i];
        if (!r.house) continue;
        const char* n=r.plan->name;
        if (!strcmp(n,"courier_news")) {
            for (uint32_t k=0;k<r.plan->uses[1];++k) {
                const auto& u=g.use[r.plan->uses[0]+k];
                if (strcmp(u.name,"np_morgue")) continue;
                pressroom=i;
                archive_at={u.p[0]-.39f,u.p[1]-.165f,u.p[2]-.03f};
            }
            continue;
        }
        if (!strcmp(n,"old_dock")) dock=i;
        else if (!strcmp(n,"kd_high")) high=i;
        else if (!strcmp(n,"ku_h0")) hall=i;
        else continue;
        Plan& p=plans[i];
        p=*r.plan;
        r.plan=&p;
        const auto* at=g.use+p.uses[0];
        p.uses[0]=uint32_t(actions.size());
        actions.insert(actions.end(),at,at+p.uses[1]);
        if (i==dock && p.seats[1]>window) {
            const auto& s=seat(r,window);
            actions.push_back({"bt_len",{s.p[0],1,s.p[2]},1.85f});
        }
        if (i==high) {
            actions.push_back({"bt_plate",{26.95f,1.5f,-4.75f},2.25f});
            actions.push_back({"bt_lock",{29,1,-4.75f},1.49f});
        }
        if (i==hall) actions.push_back({"bt_clerk",{-3.78f,1,-5.2f},1.36f});
        p.uses[1]=uint32_t(actions.size())-p.uses[0];
    }
    g.use=actions.data();
    count=actions.size();
}
int prompt(const char* n) {
    if (!strncmp(n,"bt_",3)) {
        if (!strcmp(n,"bt_len")) return lt::Pub;
        if (!strcmp(n,"bt_plate")) return lt::restored() ? lt::AtWall : -2;
        if (!strcmp(n,"bt_lock")) return lt::book.key ? -2 : lt::Lock;
        if (!strcmp(n,"bt_clerk")) return g.scene.hour>=18 && g.scene.hour<22 && !lt::book.gift ? lt::ChatClerk : -2;
    }
    if (!strcmp(n,"np_morgue") && !lt::book.paper) return lt::Inspect;
    if (!strcmp(n,"h_np_hours") && lt::book.paper && !lt::book.borrower) return lt::Borrow;
    if (!strcmp(n,"np_editor") && lt::book.free()) return lt::Donate;
    if (!strcmp(n,"kd_lost") && g.scene.hour>=6 && g.scene.hour<21) {
        if (lt::umbrella()>=0) return lt::Return;
        if (lt::restored()) return lt::AtGate;
    }
    return -1;
}
void speak() {
    const int i=spoken.next++;
    const auto line=lt::word(i,ko());
    --spoken.left;
    const auto key=lt::recording(i);
    const int ms=key ? speech::length_ms(key) : 0;
    if (ms) speech::say(key,nullptr,speech::Face);
    tell(line,(std::max)(long_enough(line),ms*.001f+.16f));
}
bool use(const Use& u) {
    int first=-1, count=1;
    const int task=prompt(u.name);
    if (task==-1) return false;
    if (task==-2 || spoken.left) return true;
    const char* cue="paper_bag";
    switch (task) {
    case lt::Inspect: lt::book.paper=1; first=lt::Volume; break;
    case lt::Borrow: lt::book.borrower=1; first=lt::Desk; break;
    case lt::Donate:
        if (!lt::give(lt::Courier,int(g.scene.minute))) return true;
        first=lt::Editor; break;
    case lt::Pub:
        first=lt::signalman();
        count=first==lt::Key ? 3 : first==lt::Listen ? 2 : 1;
        cue=first==lt::Key ? "kc_keys" : "cups"; break;
    case lt::Return:
        first=lt::U1_0+3*lt::return_one(); count=3; cue="d_drawer"; break;
    case lt::Lock: first=lt::Locked; cue="room_latch"; break;
    case lt::ChatClerk: lt::book.heard|=4; first=lt::Clerk; cue=nullptr; break;
    case lt::AtGate: first=lt::Home17; break;
    case lt::AtWall: first=lt::Names; cue=nullptr; break;
    default: return false;
    }
    if (cue) g.now.sound(cue,u.p,.58f);
    spoken={g.here,first,count};
    speak();
    return true;
}
void tick() {
    const int minute=int(g.scene.minute);
    lt::Progress p;
#if __has_include("stage.h")
    p.done=stage::section()==8 || stage::flag("done");
    for (int i=0;i<5;++i) if (stage::have(stage::Thing(stage::Leaf1+i))) p.leaves|=1u<<i;
    p.lamp=stage::have(stage::Lamp);
#if __has_include("stage_run.h")
    p.umbrellas=stage::current().p.stats.secrets;
#endif
#else
    p.done=line62.story.saved.has(kc::Left);
    p.lamp=line62.story.saved.has(kc::Loan);
#endif
    lt::progress(p,minute);
    lt::visiting(high>=0 && g.here==high);
    if (spoken.room!=g.here) spoken={};
    else if (spoken.left && g.line_left<=0) speak();
    const auto& s=line62.story;
    if (lt::restored() && s.in.here==kc::Halt && !s.saved.has(kc::Car) &&
        s.in.hour>=6 && s.in.hour<22 && s.local%960==112) {
        const float at[]={-21,1,-8.3f};
        g.now.sound("whistle_guard",at,.38f);
    }
}
void people(std::vector<Person>& out) {
    if (g.here<0 || out.size()>=kPeople) return;
    const bool platform=g.here==high && lt::book.visit==1;
    if (!platform && (g.here!=dock || lt::book.visit==1)) return;
    const auto& r=g.room[g.here];
    if (!platform && (r.plan->seats[1]<=window || !r.open)) return;
    Person q{};
    q.look=uint16_t(people_look("oldman",196217));
    q.wears=people_wears(q.look,196217);
    auto& b=q.now;
    const auto& h=*r.house;
    const auto& s=platform ? Seat{} : seat(r,window);
    const V3 pos=platform ? V3{24.8f,0,-6.8f} : V3{s.p[0],s.high,s.p[2]};
    const auto p=outside(h,pos);
    b.p[0]=p.x; b.p[1]=p.y; b.p[2]=p.z;
    b.yaw=street_yaw(h,platform ? 3.03f : s.yaw);
    b.act=platform ? ActWait : ActChairStill;
    b.manner=MannerOld;
    b.flags=kIndoors;
    b.since=float(g.steps%9000)*kTick;
    q.before=b.act; q.before_manner=b.manner;
    q.was=b;
    q.was.since-=kTick;
    out.push_back(q);
}
#include "last_train_wall.inl"
}
}
