// Inside city_game.cpp. World and room geometry stay in city coordinates.
// Only the original control routine ever sees the water-relative height.
namespace {
using wild::P;
constexpr int16_t streetRoom=253, riverRoom=179;
constexpr float swimRadius=112, swimHalf=130;
int16_t& water_status() { return at<int16_t>(tr1::lara_info(),tr1::INFO_WATER_STATUS); }
P position_in_city(uint8_t* it) {
    const auto* p=&at<int32_t>(it,tr1::ITEM_POS_X);
    return {p[0]-kX0,kY0-p[1],p[2]-kZ0};
}
void place_swimmer(uint8_t* it,P p) {
    auto* q=&at<int32_t>(it,tr1::ITEM_POS_X);
    q[0]=int(lroundf(p.x+kX0)); q[1]=int(lroundf(kY0-p.y)); q[2]=int(lroundf(p.z+kZ0));
}
bool change_room(uint8_t* it,int16_t room) {
    if (at<int16_t>(it,tr1::ITEM_ROOM)==room) return true;
    auto* items=at<uint8_t*>(g_base,tr1::RVA_ITEMS_PTR);
    if (!items || it<items || (it-items)%tr1::ITEM_STRIDE || (it-items)/tr1::ITEM_STRIDE>32767) return false;
    reinterpret_cast<void(__fastcall*)(int16_t,int16_t)>(g_base+tr1::RVA_ITEM_NEW_ROOM)(
        int16_t((it-items)/tr1::ITEM_STRIDE),room);
    return true;
}
void leave_pool(uint8_t* it,P p,bool pull,bool fall=false) {
    auto* anims=at<uint8_t*>(g_base,tr1::RVA_ANIMS_PTR);
    if (!anims || !change_room(it,streetRoom)) return;
    // As at the quays in climb.cpp. Animation 111 climbs out, 34 drops
    // when the last of the water goes away, 11 stands on the shallows.
    const int16_t number=pull ? 111 : fall ? tr1::ANIM_FALL_FORWARD : tr1::ANIM_STOP;
    auto* anim=anims+number*tr1::ANIM_STRIDE;
    place_swimmer(it,p);
    at<int16_t>(it,tr1::ITEM_ANIM)=number;
    at<int16_t>(it,tr1::ITEM_FRAME)=at<int16_t>(anim,tr1::ANIM_FIRST_FRAME);
    at<int16_t>(it,tr1::ITEM_STATE)=at<int16_t>(anim,tr1::ANIM_STATE);
    at<int16_t>(it,tr1::ITEM_GOAL)=fall ? at<int16_t>(it,tr1::ITEM_STATE) : STAND;
    at<int16_t>(it,tr1::ITEM_ROT_X)=at<int16_t>(it,0x68)=0;
    at<int16_t>(it,tr1::ITEM_FALL_SPEED)=at<int16_t>(it,tr1::ITEM_SPEED)=0;
    auto& flags=at<uint16_t>(it,tr1::ITEM_FLAGS);
    flags=uint16_t((flags&~tr1::ITEM_AIRBORNE)|(fall ? tr1::ITEM_AIRBORNE : 0));
    memset(tr1::lara_info()+0x100,0,12);
    at<int16_t>(tr1::lara_info(),tr1::INFO_GUN_STATUS)=pull ? 1 : 0;
    water_status()=0;
}
// JOY tide. Limit the translated grid to the tidal reach. No dry room
// under the sea, deck, or enclosed pool borrows the beach's water.
bool bay(P p) {
    return !wild::here() && p.z>=0 && p.z<158*1024 && p.y<-1240;
}
struct Passage {
    wild::Water water;
    float floor=0, roof=0;
    bool at_point(P p) {
        if (wild::here()) {
            if (!wild::water(p,water)) return false;
        } else {
            Ground g;
            if (!bay(p) || !ground(p.x+kX0,kY0-p.y,p.z+kZ0,g) || !g.water) return false;
            water.bed=g.height;
            water.surface=tide::sea(p.x,p.z);
        }
        floor=water.bed;
        roof=water.surface+900;
        cityphys::channel(p.x,p.y,p.z,swimRadius-4,floor,roof);
        return true;
    }
    bool open() const { return roof-floor>2*swimHalf+2; }
    // (On her feet again a hand's breadth shallower than she lost them: on a bar just that deep she would do both by turns.)
    // A low vault has no air even if the bed is near the water line.
    bool swims() const { return (wild::here() ? water.deep(floor) : water.surface-floor>tide::wade-45) || (roof<=water.surface+swimHalf && open()); }
};
bool bank(uint8_t* it,P p,float surface) {
    if (!(raw_input_flags()&(tr1::IN_ACTION_CLASSIC|tr1::IN_ACTION_MODERN)) ||
        at<int16_t>(tr1::lara_info(),tr1::INFO_GUN_STATUS)) return false;
    const float yaw=at<int16_t>(it,tr1::ITEM_ROT_Y)*(3.14159265f/32768);
    const P f{sinf(yaw),0,cosf(yaw)};
    for (float d=60;d<=370;d+=22) {
        P q=p+f*d;
        const float top=cityphys::under(q.x,surface+520,q.z,0,4).y;
        if (top<surface-36 || top>surface+520) continue;
        q=q+f*125;
        q.y=cityphys::under(q.x,surface+520,q.z,0,4).y;
        if (fabsf(q.y-top)>48 || !cityphys::space(q.x,q.y,q.z,762,100)) continue;
        const float a[]={p.x,q.y+24,p.z}, b[]={q.x,q.y+24,q.z};
        if (cityphys::ray(a,b,cityphys::SEE_FIXED).hit) continue;
        leave_pool(it,q,true);
        return true;
    }
    return false;
}
// Her place in the water is at the hips. Head and shoulders are half a body
// ahead of it: what they would go into pushes the whole of her back, a little
// each tick, so a turn on the spot beside a wall slides her clear of it.
P nose(uint8_t* it,P p,float floor,float roof) {
    constexpr float ahead=345, most=48, clear=64;
    const float yaw=at<int16_t>(it,tr1::ITEM_ROT_Y)*(3.14159265f/32768);
    const float pitch=at<int16_t>(it,tr1::ITEM_ROT_X)*(3.14159265f/32768);
    const P d{sinf(yaw)*cosf(pitch),sinf(pitch),cosf(yaw)*cosf(pitch)};
    const P q=p+d*ahead;
    const float a[]={p.x,p.y,p.z}, b[]={q.x,q.y,q.z};
    const auto r=cityphys::ray(a,b,cityphys::SEE_FIXED);
    if (r.hit) {
        const float back=(std::min)(most,ahead*(1-r.t));
        cityphys::Walk w;
        w.who=-1; w.radius=swimRadius; w.height=2*swimHalf; w.climb=0;
        w.from[0]=p.x; w.from[1]=p.y-swimHalf; w.from[2]=p.z;
        w.to[0]=p.x-d.x*back; w.to[1]=w.from[1]; w.to[2]=p.z-d.z*back;
        const auto s=cityphys::slide(w);
        if (!s.stuck) { p.x=s.pos[0]; p.z=s.pos[2]; }
        p.y-=d.y*back;
    }
    const float head=p.y+d.y*ahead;
    if (head<floor+clear) p.y+=(std::min)(most,floor+clear-head);
    else if (head>roof-clear) p.y-=(std::min)(most,head-roof+clear);
    return p;
}
// The original swim states supply direction, pitch, acceleration and dives.
// The same sweep as on land stops a current or a kick at the walls. Clip
// vertically against both sides of the nearest deck, never the street above.
void swim_step(uint8_t* it) {
    P start{was.x-kX0,kY0-was.y,was.z-kZ0};
    Passage from;
    if (!from.at_point(start) || !from.open()) return;
    const bool surface=water_status()==2;
    P next=wild::here() ? start+from.water.swim(position_in_city(it)-start) : position_in_city(it);
    if (surface && !wild::here()) {
        // A small fraction of the surf current, swept against the shore
        // together with the stroke, never applied after collision.
        const auto wave=swash::at(start.x,start.z);
        if (wave.valid && wave.depth>.1f) {
            next.x+=std::clamp(wave.vx*2.f,-3.f,3.f);
            next.z+=std::clamp(wave.vz*2.f,-3.f,3.f);
        }
    }
    const float lo=from.floor+swimHalf+1, hi=from.roof-swimHalf-1;
    next.y=std::clamp(surface ? from.water.surface-1 : next.y,lo,hi);
    cityphys::Walk w;
    w.who=-1; w.radius=swimRadius; w.height=2*swimHalf; w.climb=0;
    w.from[0]=start.x; w.from[1]=start.y-swimHalf; w.from[2]=start.z;
    w.to[0]=next.x; w.to[1]=next.y-swimHalf; w.to[2]=next.z;
    const auto s=cityphys::slide(w);
    next.x=s.stuck ? start.x : s.pos[0]; next.z=s.stuck ? start.z : s.pos[2];
    Passage dest;
    if (!dest.at_point({next.x,start.y,next.z}) || !dest.open() ||
        next.y<dest.floor+swimHalf-25 || next.y>dest.roof-swimHalf+2) {
        next.x=start.x; next.z=start.z;
        dest=from;
    }
    if (!surface) next=nose(it,next,dest.floor,dest.roof);
    if (!dest.swims() && cityphys::space(next.x,dest.floor,next.z,762,100)) {
        next.y=dest.floor;
        leave_pool(it,next,false);
        return;
    }
    if (surface && bank(it,next,dest.water.surface)) return;
    if (surface) next.y=dest.water.surface-1;
    next.y=std::clamp(next.y,dest.floor+swimHalf+1,dest.roof-swimHalf-1);
    // Let LaraControl see dry air at the end of an upward stroke. Its
    // own transition puts her in surface tread and starts refilling air.
    next.y=(std::min)(next.y,dest.water.surface+(surface ? -1.f : 2.f));
    place_swimmer(it,next);
}
}

void native_lara(void (__fastcall* control)(uintptr_t),uintptr_t arg) {
    auto* it=tr1::lara_item();
    if (!her_turn || !was.good || !it || climb::busy() ||
        at<int32_t>(g_base,tr1::RVA_LEVEL_NUMBER)!=0 || at<int16_t>(it,tr1::ITEM_HITPOINTS)<=0 ||
        (at<int16_t>(it,tr1::ITEM_ROOM)!=streetRoom && at<int16_t>(it,tr1::ITEM_ROOM)!=riverRoom) ||
        (water_status()!=0 && water_status()!=1 && water_status()!=2)) { control(arg); return; }
    P p=position_in_city(it);
    const bool coast=bay(p);
    if (!wild::here() && !coast) { control(arg); return; }
    Passage channel;
    const bool found=channel.at_point(p);
    const bool swimming=water_status()!=0;
    if (coast && !found) {
        // Including a save in water that has since left this bar.
        Ground g;
        if (ground(p.x+kX0,kY0-p.y,p.z+kZ0,g) && g.surface==cityphys::SAND &&
            (swimming || (!airborne(it) && p.y<g.height))) {
            p.y=kY0-tide::restored(p.x,p.z,g.height,at<int32_t>(it,tr1::ITEM_POS_Y),water_status());
            leave_pool(it,p,false);
        }
        control(arg);
        return;
    }
    const int16_t state=at<int16_t>(it,tr1::ITEM_STATE);
    const float depth=channel.water.surface-p.y;
    if (!found || !channel.open() || !channel.swims() || (!swimming &&
        (state==55 || (airborne(it) ? depth<0 : depth<=(coast ? tide::wade : .9f*rooms::kMetre))))) {
        if (swimming) {
            const float floor=found ? channel.floor : cityphys::under(p.x,p.y,p.z,0,8).y;
            const bool drop=!coast && (floor>p.y+30 || p.y-floor>.95f*rooms::kMetre);
            if (!drop) p.y=floor;
            leave_pool(it,p,false,drop);
        }
        control(arg);
        return;
    }
    auto& grid=wild::poolGrid;
    if (!grid.begin(tr1::rooms(),at<int16_t>(g_base,tr1::RVA_ROOM_COUNT),
        at<int32_t>(it,tr1::ITEM_POS_X),at<int32_t>(it,tr1::ITEM_POS_Y),at<int32_t>(it,tr1::ITEM_POS_Z),
        coast ? tide::surface(p.x,p.z) : int(lroundf(kY0-channel.water.surface)),int(lroundf(kY0-channel.floor)))) { control(arg); return; }
    struct Restore { ~Restore() { wild::poolGrid.end(); } } restore;
    // At the surface the game wants a floor a man's height down before it lets her swim a stroke. How deep it is, is seen to in swim_step.
    if (water_status()==2) grid.bottom=(std::max)(grid.bottom,760);
    auto& y=at<int32_t>(it,tr1::ITEM_POS_Y);
    const bool air=channel.roof>channel.water.surface+swimHalf;
    // Walk off a submerged step, or let a rising tide lift her. Trigger
    // the native surfacing transition instead of dropping to the bed.
    if (!swimming && !airborne(it) && air) {
        water_status()=1;
        y=-1;
    }
    // A rising level can close the last air pocket under a low ceiling.
    // Re-enter through LaraControl so it selects the dive animation.
    if (water_status()==2 && !air) water_status()=0;
    // In the swim/wade hysteresis band the save recovery function
    // places Lara on the seabed. A live surface stroke stays at the top.
    if (water_status()==2) y=1;
    else if (coast && water_status()==1) y=(std::min)(y,grid.bottom-131);
    const bool up=water_status()==1 && y<=0 && air;
    if (up) y=-1;
    change_room(it,up ? streetRoom : riverRoom);
    control(arg);
}

