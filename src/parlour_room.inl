// Inside city_rooms.cpp. Keep two regular customers even when no diary sends
// a party here. The other tables use the town's ordinary visiting hours.
namespace ices {
bool here(const Room& r) { return !strncmp(r.plan->name,"bassi",16); }
void horn(const Room& r,walkers::Walkers& folk,const walkers::Scene& w) {
    auto& a=parlour::record;
    if (!a.pending && !a.disc.spinning()) return;
    const auto& h=*r.house;
    a.step(std::hypot(w.px-h.o[0],w.pz-h.o[2])<36*M,[&](){
        const auto p=outside(h,{-1.60f,1.97f,-7.76f});
        const float at_[]={p.x,p.y,p.z};
        return citysound::play("bassi_voice",at_);
    });
    if (!a.disc.spinning() || a.disc.tick%5) return;
    a.crowd.clear();
    for (int i=0;i<folk.size();++i) {
        const auto& person=folk[i];
        if (person.doing!=walkers::Walk && person.doing!=walkers::Stand && person.doing!=walkers::Talk &&
            person.doing!=walkers::Browse && person.doing!=walkers::Hurry) continue;
        const auto p=inside(h,person.now.x,person.now.y,person.now.z);
        if (!a.street(p.x,p.y,p.z)) continue;
        if (folk.hold(person.id,h.o[0],h.o[2],.24f)) a.crowd.push_back(person.id);
    }
}
void family(Room& r,const walkers::Walkers& folk) {
    if (!here(r)) return;
    for (int i : {0,1,6}) {
        // Two regulars and the keeper. She is there even before the town
        // has finished going through the diaries of all its citizens.
        if (i>=int(r.taken.size())) continue;
        Guest e=make(r,folk,173u+i,walkers::ToWork,1,-1,i==6,true);
        e.id=0x41000000u+i;
        e.lodger=true;
        if (i!=6) e.look=uint16_t(people_look(i ? "man" : "woman",1936u+i));
        e.seat=i;
        r.taken[i]=int(e.id)+1;
        r.guests.push_back(e);
        settle(r,r.guests.back(),true);
    }
}
void sit(const Room& r,int place) {
    auto* it=tr1::lara_item();
    if (!it || bench::busy()) return;
    const auto& h=*r.house;
    const auto p=outside(h,{-2.52f,0,place ? -7.13f : -5.89f});
    bench::sit({p.x,p.y,p.z,h.along[0],h.along[1],.30f*M,.32f*M},it);
    parlour::chair=bench::owns(it);
}
bool holding=false;
#include "parlour_play.inl"
void take(Room& r,const Use& u) {
    if (!strcmp(u.name,"ice_stage") && offered()) { begin(); return; }
    if (!strncmp(u.name,"ice_sit",7)) sit(r,u.name[7]=='1');
    if (!strcmp(u.name,"ice_order")) {
        if (!parlour::serving.order(year::today())) g.now.say("ice_full");
        else { g.now.sound("mug_down",u.p); r.heed=2.f; }
    }
}
bool show(const Use& u) {
    if (!strcmp(u.name,"ice_order")) return g.lara.x>-1.24f && std::fabs(g.lara.z-u.p[2])<.85f;
    if (!strcmp(u.name,"ice_stage")) return offered() && g.lara.x> -1.22f;
    if (!strncmp(u.name,"ice_sit",7)) return g.lara.x>-2.3f && std::fabs(g.lara.z-u.p[2])<.62f;
    return true;
}
void room(const Room& r) {
    if (!r.house || !here(r)) return;
    const auto& h=*r.house;
    const std::lock_guard<std::mutex> lock(parlour::gate);
    auto& q=parlour::picture;
    q.origin={h.o[0],h.o[1],h.o[2]};
    q.disc=parlour::record.disc;
    q.tray=parlour::stage; q.set=offered() || q.tray.active;
    q.c=h.along[0]; q.s=h.along[1]; q.lamps=r.lamps;
}
void away() {
    if (holding) palm::hold({},0);
    holding=false;
    if (parlour::stage.active) end();
    parlour::serving={};
    const std::lock_guard<std::mutex> lock(parlour::gate);
    parlour::picture.visible=false;
}
void clear() {
    away();
    parlour::chair=parlour::sitting=false;
    rehearsal=false;
    parlour::stage={};
    if (parlour::record.disc.spinning()) parlour::record={};
    parlour::publish({});
}
void tick(uint8_t* it,bool action) {
    if (parlour::sitTest>0) {
        --parlour::sitTest;
        if (g.here>=0 && here(g.room[g.here]) && g.lara.z< -5) {
            parlour::sitTest=0;
            parlour::serving.order(year::today());
            sit(g.room[g.here],0);
        }
    }
    auto& food=parlour::serving;
    if (!food.left && !food.lift && !holding) return;
    auto* info=tr1::lara_info();
    const bool can=info && !at<int16_t>(info,tr1::INFO_WATER_STATUS) && !at<int16_t>(info,tr1::INFO_GUN_STATUS) && at<int16_t>(it,tr1::ITEM_HITPOINTS)>0;
    const bool visible=can && !g.now.busy() && !quest_scene_on() && !input_gate_active() &&
                       (!bench::busy() || parlour::sitting) && (food.left || food.lift);
    const float yaw=at<int16_t>(it,tr1::ITEM_ROT_Y)*(kPi/32768.f);
    float x=float(at<int32_t>(it,tr1::ITEM_POS_X))-kX0,y=kY0-at<int32_t>(it,tr1::ITEM_POS_Y),z=float(at<int32_t>(it,tr1::ITEM_POS_Z))-kZ0;
    if (visible) {
        if (parlour::sitting && action) food.taste();
        if (food.step(!bench::busy() && std::abs(at<int16_t>(it,tr1::ITEM_SPEED))>0)) {
            const float ear[]={x,y+M,z};
            citysound::play("tea_sip",ear,.32f,food.hot ? 1.f : 1.18f);
        }
        const float up=food.up(), right=.228f-.206f*up, forward=.39f-.205f*up-(parlour::sitting?.495f:0);
        x+=M*(std::sin(yaw)*forward+std::cos(yaw)*right);
        z+=M*(std::cos(yaw)*forward-std::sin(yaw)*right);
        y+=M*(1.11f+(.37f+(food.hot?.04f:.009f*(3-food.left)))*up-(parlour::sitting?.35f:0));
        palm::hold({x+kX0,kY0-y,z+kZ0},1);
    } else if (holding) palm::hold({},0);
    holding=visible;
    const std::lock_guard<std::mutex> lock(parlour::gate);
    auto& q=parlour::picture;
    q.food={x,y,z}; q.visible=visible; q.serving=food;
}
}
