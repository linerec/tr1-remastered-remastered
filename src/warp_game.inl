// To a place of the list at once (warps.h; F11, Cheats). From the house she is first set down in the town's own room of the engine.
// The rest, and all of it when she is in the town, is the cut the closed line uses (step_wild).
namespace {
struct Warp { int to=-1, room=-1, wait=0, ticks=0; } warp62;
constexpr int kTownRoom=253;

int warp_room(const char* name) {
    for (size_t i=0;name && i<g.room.size();++i)
        if (g.room[i].house && !strncmp(g.room[i].plan->name,name,16)) return int(i);
    return -1;
}
// Where that is, in units of the town, y up; the street's own height comes from the map.
bool warp_spot(const warps::Place& p,int& id,wild::P& dest,float& yaw) {
    id=-1; yaw=p.yaw*kPi/180;
    if (p.kind==warps::Quay) { dest={p.x*1024,p.y,p.z*1024}; return true; }
    if (p.kind==warps::Street || p.kind==warps::Sea || p.kind==warps::Slip) dest={p.x*1024,0,p.z*1024};
    else {
        const int room=warp_room(p.room);
        if (room<0) return false;
        const House& h=*g.room[size_t(room)].house;
        const V3 q=outside(h,{p.x,p.y,p.z});
        dest={q.x,q.y,q.z};
        yaw=street_yaw(h,yaw);
        if (p.kind!=warps::Door) { id=room; return true; }
    }
    Ground a{};
    if (ground(dest.x+kX0,-30000,dest.z+kZ0,a) && !a.water) dest.y=a.height;
    return true;
}
// Free ground nearest to it, off the carriageway if there is any.
void warp_clear(wild::P& dest) {
    for (int any=0;any<2;++any) for (int ring=0;ring<36;++ring) for (int i=0;i<(ring?6*ring:1);++i) {
        const float t=ring?2*kPi*float(i)/float(6*ring):0.f, x=dest.x+260*ring*sinf(t), z=dest.z+260*ring*cosf(t);
        Ground a{};
        if (!ground(x+kX0,-30000,z+kZ0,a) || a.water || a.built || (!any && !a.surface)) continue;
        cityphys::Walk w;
        w.who=-1;
        w.from[0]=w.to[0]=x; w.from[1]=w.to[1]=a.height; w.from[2]=w.to[2]=z;
        const auto check=cityphys::slide(w);
        if (check.stuck || check.over<a.height+w.height || check.on>a.height+60) continue;
        dest={check.pos[0],a.height,check.pos[2]};
        return;
    }
}
// The closed line stands as it would if she had come this far by her own way: the gates behind her open, and from the clerk's desk on
// she has her ticket and the lamp. What lies ahead is left as it is.
void warp_story(const warps::Place& p,int id,wild::P dest) {
    auto& s=line62.story;
    auto& r=st::current();
    s.saved.flags|=kc::Roster|kc::Key;
    s.failing=0;
    if (kc::room(p.room)==kc::Coats && !s.saved.has(kc::Left)) s.saved.pass=1;
    if (p.lamp) {
        if (!s.saved.has(kc::Ticket)) s.saved.date=unsigned(year::today())%365;
        s.saved.flags|=kc::Ticket|kc::Loan;
        s.saved.pass=3;
    }
    if (!r.ready) return;
    r.dark=0;
    const auto bell=r.hooks.bell;
    r.hooks.bell=nullptr;
    for (int n=1;n<=p.gates;++n) r.open(n);
    if (p.lamp) { r.give(st::Ticket,r.her); r.give(st::Lamp,r.her); }
    r.hooks.bell=bell;
    r.restore();
    s.gates=r.p.gates;
    const V3 q=inside(*g.room[size_t(id)].house,dest.x,dest.y,dest.z);
    r.her={q.x,q.y,q.z,p.yaw*kPi/180};
    r.mark(id,r.her);
}
// From the green door again. The file of before stays beside the new one.
void warp_again() {
    auto& s=line62.story;
    auto& r=st::current();
    if (!game62.path.empty()) CopyFileW(game62.path.c_str(),(game62.path+L".before").c_str(),FALSE);
#ifdef STAGE_BEASTS
    if (r.here>=0) beasts::leave();
#endif
    r.again();
    s.saved.flags=kc::Roster|kc::Key;
    s.saved.pass=1; s.saved.level=0;
    s.phase=kc::Waiting;
    s.train=s.seated=s.failing=s.breath=s.dark=s.outages=s.stuck=s.guardDoor=0;
    s.until=18*kc::hz; s.hint=-1;
    s.parked=s.signalReady=false;
    s.gates=0;
    s.offset=s.doors=s.steps=0;
    game62.legacy=0;
    s.place();
}
bool warped(uint8_t* item,wild::P feet,wild::Step& step) {
    auto& m=warp62;
    if (m.wait>0) {
        ++m.ticks;
        if (m.wait>10 && arrived(m.room)) m.wait=10;
        if (!--m.wait) log("warp: she stands in room %d of %d after %d ticks, %.1f %.2f %.1f",g.here,m.room,m.ticks,feet.x/1024,feet.y/M,feet.z/1024);
    }
    if (m.to<0) return false;
    const auto& p=warps::places[m.to];
    m.to=-1;
    int id;
    wild::P dest{};
    float yaw;
    if (!warp_spot(p,id,dest,yaw)) return false;
    if (id<0 && p.kind!=warps::Quay) warp_clear(dest);
    if (p.kind==warps::Again) warp_again();
    if (p.kind==warps::Closed) warp_story(p,id,dest);
    game62.cut=-1; line62.cut=kc::Away;
    stand62(item);
    step=wild::step(id,dest,true);
    step.room=id; step.reset=step.cut=true;
    step.move={feet,dest,yaw-at<int16_t>(item,tr1::ITEM_ROT_Y)*kPi/32768};
    if (p.kind==warps::Closed) line62.story.fadeIn=24;
    m.room=id; m.wait=180; m.ticks=0;                                   // dark until what is to be seen there is on the card, six seconds at most
    log("warp: %s, %.1f %.2f %.1f of the town, room %d",p.room?p.room:"street",dest.x/1024,dest.y/M,dest.z/1024,id);
    return true;
}
float warp_dark() { return warp62.wait>0?(std::min)(1.f,warp62.wait/10.f):0.f; }
}
bool rooms_ready() {
    const std::lock_guard<std::mutex> hold(gate);
    return g.on;
}
bool rooms_warp(uint8_t* item,int index) {
    const std::lock_guard<std::mutex> hold(gate);
    if (!g.on || !item || unsigned(index)>=unsigned(warps::count) || g.ride.from>=0 || g.line_.stair>=0 || rooms_aboard()) return false;
    const auto& p=warps::places[index];
    auto* const items=*reinterpret_cast<uint8_t**>(g_base+tr1::RVA_ITEMS_PTR);
    auto* const pos=&at<int32_t>(item,tr1::ITEM_POS_X);
    const bool town=pos[2]>kZ0;
    int id=-1;
    wild::P dest{};
    float yaw=0;
    if (p.kind==warps::Museum) {
        if (town) { warp62=Warp(); line62.cut=kc::Museum; return true; }
        if (!gallery62(item,dest)) return false;
    } else {
        if (!warp_spot(p,id,dest,yaw)) return false;
        if (at<int16_t>(item,tr1::ITEM_ROOM)!=kTownRoom)
            reinterpret_cast<void(__fastcall*)(int16_t,int16_t)>(g_base+tr1::RVA_ITEM_NEW_ROOM)(int16_t((item-items)/tr1::ITEM_STRIDE),int16_t(kTownRoom));
        warp62.to=index;
        if (town) return true;
    }
    climb::dry_land(item);
    stand62(item);
    pos[0]=int32_t(std::lround(dest.x+kX0)); pos[1]=int32_t(std::lround(kY0-dest.y)); pos[2]=int32_t(std::lround(dest.z+kZ0));
    auto* const view=reinterpret_cast<int16_t*>(g_base+tr1::RVA_MOVE_REF_YAW);
    for (auto* q:{view,view+1,&at<int16_t>(item,tr1::ITEM_ROT_Y),reinterpret_cast<int16_t*>(g_base+tr1::RVA_MOVE_ANGLE)}) *q=int16_t(std::lround(yaw*32768/kPi));
    int up=700;
    for (const uint32_t rva:{uint32_t(tr1::RVA_CAMERA_POS_X),uint32_t(tr1::RVA_CAMERA_TARGET_X)}) {
        auto* const e=reinterpret_cast<int32_t*>(g_base+rva);
        e[0]=pos[0]; e[1]=pos[1]-up; e[2]=pos[2];
        if (p.kind!=warps::Museum) *reinterpret_cast<int16_t*>(g_base+rva+12)=int16_t(kTownRoom);
        up=500;
    }
    return true;
}
