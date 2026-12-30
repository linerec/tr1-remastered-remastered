// Included in quest.cpp, on the game thread. Only the matched traffic build owns these slots.
bool spar_enabled = true;
struct Fight {
    spar::Sequence seq;
    encounter::Swing swing;
    bool consumed=false;
    spar::Defence defence;
    spar::Style style=spar::Original;
    bool answering=false;
    int notice=0;
    int flinch=-1; // BRAWL
    bool aim = false, press = false, held = false, busy = false, camera = false;
    int alarm = 0, grace = 0;
    int hint = -1, finish = 0, recoil = -1, age = 0;
} fight;
auto& bout=fight;       // for the code outside this namespace, where "fight" is also the street fight

void spar_reset() { fight = {}; street::state().partner=-1; }

bool spar_ready() {
    const auto& s = street::state();
    return spar_enabled && s.ready && s.sparring && g_sess.level == 0 &&
           *reinterpret_cast<int32_t*>(g_base + tr1::RVA_LEVEL_NUMBER) == 0;
}

bool spar_person(int item) {
    return street::person(item) && !bodies[item].down && bodies[item].hp > 0 &&
        (at<uint16_t>(item_at(item), tr1::ITEM_FLAGS) & tr1::ITEM_STATUS_MASK) != tr1::ITEM_STATUS_MASK &&
        at<int16_t>(item_at(item), tr1::ITEM_OBJECT) == street::state().slots[item].oid;
}

// A quest keeper may stand inside the temporary wall that stops Lara.
// Only conversation may end on that exact sector. Never change its floor.
bool dialogue_cell(int16_t room,int x,int z){
    if(room<0 || room>=*reinterpret_cast<int16_t*>(g_base+tr1::RVA_ROOM_COUNT))return false;
    auto r=tr1::rooms()+size_t(room)*tr1::ROOM_STRIDE;
    const int nx=at<int16_t>(r,tr1::ROOM_NX),nz=at<int16_t>(r,tr1::ROOM_NZ);
    const int xi=x-(at<int32_t>(r,tr1::ROOM_X)>>10),zi=z-(at<int32_t>(r,tr1::ROOM_Z)>>10);
    if(xi<=0 || xi>=nx-1 || zi<=0 || zi>=nz-1)return false;
    auto s=at<uint8_t*>(r,tr1::ROOM_SECTORS)+size_t(zi+xi*nz)*tr1::SECTOR_STRIDE;
    for(const auto& bar:g_bar)if(bar.closed)
        for(const auto& cell:bar.cells)if(cell.p==s)return ours(s);
    return false;
}

// Sample the line between actors at chest height and follow room portals.
bool spar_clear(uint8_t* from, uint8_t* to, bool dialogue) {
    auto a = street_pose(from), b = street_pose(to);
    int16_t room = at<int16_t>(from, tr1::ITEM_ROOM);
    int steps = 1 + int(std::hypot(a.x-b.x, a.z-b.z) / 48);
    for (int i = 1; i <= steps; ++i) {
        float t = float(i) / steps;
        int y = int(a.y + (b.y-a.y)*t) - 510, ceiling = 0;
        const int x=int(a.x+(b.x-a.x)*t),z=int(a.z+(b.z-a.z)*t);
        if(dialogue && room==at<int16_t>(to,tr1::ITEM_ROOM) && (x>>10)==(int(b.x)>>10) &&
           (z>>10)==(int(b.z)>>10) && dialogue_cell(room,x>>10,z>>10))return true;
        int floor = floor_at(x, y, z, &room, &ceiling);
        if (floor == tr1::NO_HEIGHT || ceiling == tr1::NO_HEIGHT || floor < y || ceiling > y) return false;
    }
    return room == at<int16_t>(to, tr1::ITEM_ROOM);
}

#include "city_brawl_spar.inl" // BRAWL
spar::Target spar_find(uint8_t* lara) {
    spar::Target best=city_opponent(lara);
    const auto here = street_pose(lara);
    for (const auto& npc : g_npc) {
        if (npc.walking || npc.turning || !spar_person(npc.item)) continue;
        auto it = item_at(npc.item);
        const auto q = spar::relative(here, street_pose(it), npc.item);
        if (!q.inReach() || !spar_clear(lara,it)) continue;
        if ((fight.seq.hits && fight.seq.locked==npc.item) ||
            (fight.defence.reply && fight.defence.attacker==npc.item)) return q;
        if (best.item >= 0 && best.score() <= q.score()) continue;
        best = q;
    }
    return best;
}

#include "street_social.inl"
namespace performance {bool moving_clip(uint8_t* lara);}

bool spar_free(uint8_t* lara) {
    return lara && !g_scene.on && !g_run.on && !bike_riding() && !menu_is_open() && !wheel_is_open() &&
           !at<int16_t>(tr1::lara_info(), tr1::INFO_GUN_STATUS) && lara_free(lara) && lara_still(lara) &&
           !lara_gesturing(lara);
}

void spar_stop(uint8_t* lara) {
    street::state().partner=-1;
    if (fight.camera && !g_scene.on) g_cam_want = false;
    fight.camera = false;
    fight.busy = false;
    fight.finish = 0;
    fight.seq = {};
    fight.defence.active=fight.defence.reply=fight.notice=0;
    fight.answering=false;
    if (lara && spar_ready()) {
        const int a = at<int16_t>(lara, tr1::ITEM_ANIM);
        if ((a >= spar::first && a < spar::first + spar::Count) || spar::styled(a)) npc_set_anim(lara, 103);
    }
}

bool walking_free(uint8_t* lara) {
    return spar_ready() && lara && lara_free(lara) && !g_scene.on && !g_run.on &&
        !bike_riding() && !wheel_is_open() && !menu_is_open() && fight.recoil<0 &&
        !at<int16_t>(tr1::lara_info(),tr1::INFO_GUN_STATUS) && !lara_gesturing(lara) &&
        performance::moving_clip(lara);
}
bool attack_button(uint32_t raw) {
    if(!fight.busy && !fight.swing.active() && !(raw&0x20) &&
        actkey::holder().who!=actkey::Nobody)return false;     // the key is a talk's, a car's, a door's: no fist
    if((game_focused() && (GetAsyncKeyState('E') & 0x8000)) || cycle_prompt() || estate_car_prompt())return false;
    auto iface=at<uint8_t*>(g_base,tr1::RVA_IFACE_PTR);
    const bool modern=iface && (iface[tr1::IFACE_FLAGS]&2) && at<int32_t>(iface,tr1::IFACE_SCHEME)!=3;
    return !modern || (raw&tr1::IN_ACTION_MODERN);
}
// The startup cone only decides whether to play a swing. At contact a different
// person can be in the way, or the swing can have passed through empty air.
int walk_candidate(uint8_t* lara,bool contact) {
    const auto p=street_pose(lara);
    int best=-1;
    float score=1e6f;
    const auto t=city_opponent(lara); // BRAWL
    if(t.item>=brawl::first){
        const street::Local v{std::sin(t.bearing)*t.distance,std::cos(t.bearing)*t.distance};
        const float rank=contact?fight.swing.score(v,0):v.v+.75f*std::fabs(v.u);
        if(encounter::Swing::inLane(v,0) && rank>=0){score=rank;best=t.item;}
    }
    for(const auto& npc:g_npc){
        if(npc.walking || npc.turning || !spar_person(npc.item))continue;
        auto other=item_at(npc.item);
        const auto b=street_pose(other);
        const auto local=street::relative(p,b.x,b.z);
        if(!encounter::Swing::inLane(local,b.y-p.y))continue;
        float rank=contact?fight.swing.score(local,b.y-p.y):local.v+.75f*std::fabs(local.u);
        if(rank<0 || rank>=score || !spar_clear(lara,other))continue;
        score=rank;best=npc.item;
    }
    return best;
}
void end_swing() {
    fight.swing={};
    street::state().partner=-1;
}
void spar_pre() {
    auto lara=tr1::lara_item();
    const uint32_t raw=raw_input_flags();
    const uint32_t action=tr1::IN_ACTION_CLASSIC | tr1::IN_ACTION_MODERN;
    const bool down=(raw&action)!=0;
    fight.press=down && !fight.held;
    fight.held=down;
    fight.consumed=false;
    fight.aim=false;
    fight.hint=-1;
    const bool moving=(raw&0xc0f) || raw_input_axis(0) || raw_input_axis(1);
    const bool other=(raw&0x1310)!=0; // Jump, Look, Roll and inventory actions stay native.
    if(fight.swing.active()){
        if(!walking_free(lara) || other || (raw&0x20))end_swing();
        else {
            if(down && attack_button(raw)){
                at<uint32_t>(g_base,tr1::RVA_INPUT_FLAGS)&=~action;
                fight.consumed=true;
            }
            return;
        }
    }
    if(fight.press && !fight.busy && !other && !(raw&0x20) && walking_free(lara) &&
       (moving || !lara_still(lara)) && (!g_ui.prompt[0] || life::live.focus>=0) && attack_button(raw)){
        int i=walk_candidate(lara,false);
        if(i<0)i=spar_find(lara).item;
        if(i>=0){
            const auto p=street_pose(lara);
            auto side=i>=brawl::first?city_opponent(lara).bearing:street::relative(p,street_pose(item_at(i)).x,street_pose(item_at(i)).z).u; // BRAWL
            fight.swing={side<0?spar::Left:spar::Right,0,i};
            street::state().partner=i>=brawl::first?-1:i; // BRAWL
            fight.consumed=true;
            at<uint32_t>(g_base,tr1::RVA_INPUT_FLAGS)&=~action;
            if(cfg_testing())log("street: moving attack near %d speed %d",i,int(at<int16_t>(lara,tr1::ITEM_SPEED)));
            return;
        }
    }
    if (!spar_ready() || !spar_free(lara) || other || moving) {
        if (fight.busy) spar_stop(lara);
        return;
    }
    // Keep normal draw when equipped. Walk + Aim explicitly selects unarmed practice.
    if ((raw & 0x20) && !fight.busy && !(raw & tr1::IN_SLOW) &&
        (carried(tr1::O_PISTOLS) || carried(tr1::O_SHOTGUN) || carried(tr1::O_UZIS) || carried(tr1::O_MAGNUMS))) return;
    fight.aim = (raw & 0x20) != 0;
    if (!fight.busy && !fight.aim) {
        if (!fight.press || !attack_button(raw) || social::apology_target(lara)>=0) return;
        fight.hint = spar_find(lara).item;
        if (fight.hint < 0) return;
    }
    fight.busy = true;
    at<uint32_t>(g_base,tr1::RVA_INPUT_FLAGS) &= ~(0x20 | action);
}

bool spar_approach(uint8_t* lara, int item, const spar::Sequence& seq) {
    if (item>=brawl::first) return city_approach(lara,item,seq); // BRAWL
    if (!spar_person(item)) return false;
    auto target = item_at(item);
    auto a = street_pose(lara), b = street_pose(target);
    auto& yaw = at<int16_t>(lara, tr1::ITEM_ROT_Y);
    yaw = turn_toward(yaw, yaw_to(b.x-a.x, b.z-a.z), 0x1000);
    if (!seq.weaving()) return true;
    float d = std::hypot(b.x-a.x, b.z-a.z);
    if (d < 128 || d > 1030 || std::fabs(a.y-b.y) > 106 || !spar_clear(lara, target)) return false;
    float dz = (b.z-a.z)/d, dx = (b.x-a.x)/d;
    float t = (seq.tick + 1) / 7.f;
    float fraction = 1 - spar::ease(t - 1.f/7);
    float step = (d-318) * (1 - (1-spar::ease(t)) / fraction);
    float weave = (seq.move == spar::WeaveLeft ? -1.f : 1.f) * std::sin(2*street::pi*(t-.07f)) * 17;
    int x = int(std::lround(a.x + dx * step + dz * weave));
    int z = int(std::lround(a.z + dz * step - dx * weave));
    if (estate_car_blocks(x, int(a.y), z, 152, int(a.x), int(a.z))) return false;
    for (const auto& r : g_npc) {
        if (r.item == item || !spar_person(r.item)) continue;
        auto p = street_pose(item_at(r.item));
        if (std::fabs(p.y-a.y) < 700 && step_blocked(a.x,a.z,x,z,p.x,p.z,290)) return false;
    }
    if (!route_clear(int(a.x), int(a.z), int(a.y), at<int16_t>(lara, tr1::ITEM_ROOM), x, z, 112,
        [](int px, int py, int pz, int16_t& room, int& h) {
            int ceiling;
            h = floor_at(px, py-256, pz, &room, &ceiling);
            return route_floor(py,h,ceiling,tr1::NO_HEIGHT) && std::abs(py-h) <= 64;
        })) return false;
    return npc_move(lara, item_index(lara), x, z);
}

// A short two-shot uses the dialogue camera's existing blend. Leave the normal view near walls.
void spar_view(uint8_t* lara, int item) {
    if (fight.camera) g_cam_want = false;
    fight.camera = false;
    if (!spar_person(item)) return;
    auto a = street_pose(lara), b = street_pose(item_at(item));
    float d = std::hypot(b.x-a.x,b.z-a.z);
    if (d < 100 || d > 970) return;
    float x = (a.x+b.x)*.5f, z = (a.z+b.z)*.5f, dx = (b.x-a.x)/d, dz = (b.z-a.z)/d;
    float back = 410 + d*.31f, side = 835 + d*.32f;
    if (fight.seq.move == spar::Kick) {
        float zoom = spar::ease(fight.seq.tick / 12.f);
        x += 184*zoom*dx;
        z += 184*zoom*dz;
        back += 180*zoom;
        side += 215*zoom;
    }
    const float cx = x - dx*back + dz*side, cz = z - dz*back - dx*side;
    int16_t room = at<int16_t>(lara, tr1::ITEM_ROOM);
    for (int j = 1; j <= 12; ++j) {
        int ceiling = 0, y = int(a.y) - 604;
        int h = floor_at(int(x+(cx-x)*j/12), y, int(z+(cz-z)*j/12), &room, &ceiling);
        if (h == tr1::NO_HEIGHT || ceiling == tr1::NO_HEIGHT || h < y+96 || ceiling > y-96) return;
    }
    g_cam_shot = Shot::kView;
    g_cam_view[0] = cx; g_cam_view[1] = a.y-604; g_cam_view[2] = cz;
    g_cam_look[0] = x; g_cam_look[1] = (a.y+b.y)*.5f-480; g_cam_look[2] = z;
    fight.camera = g_cam_want = true;
}

void spar_alert(uint8_t* lara, int victim, bool alarm) {
    street_event(alarm?crowd::Noise:crowd::Scuffle,item_index(lara),victim);
    if(alarm)return;
    for (size_t k=0;k<g_npc.size();++k) {
        auto& r=g_npc[k];
        int i = r.item;
        if (i != victim || r.walking || r.turning || !spar_person(i)) continue;
        auto it = item_at(i);
        auto b = street_pose(it);
        auto& mind = bodies[i].mind;
        bodies[i].attention={};
        mind.fromIncident=false;
        if (mind.mood == spar::Calm) {
            mind.x = int(b.x); mind.z = int(b.z); mind.yaw = at<int16_t>(it,tr1::ITEM_ROT_Y);
        }
        ++mind.hits;
        const auto& def=g_script.npcs[k];
        const auto who=social::traits(i,def);
        mind.mood=bodies[i].personal.hit(who,mind.hits,street::carriesTray(street::state().slots[i].oid),
                                         fight.swing.active());
        if (const auto* p = life::plan(i)) {
            if (!street::carriesTray(street::state().slots[i].oid)) {
                switch (residents::reaction(*p,false,mind.hits)) {
                    case residents::Leave: mind.mood = spar::Flee; break;
                    case residents::Watch: mind.mood = spar::Watch; break;
                    case residents::Protest: mind.mood = spar::Angry; break;
                    case residents::Confront: mind.mood = spar::Rush; break;
                }
            }
        }
        life::event(i,residents::Hit);
        mind.life = mind.mood == spar::Flee ? 104 : mind.mood == spar::Watch ? 94 : 230;
        mind.cooldown = 12;
        if(fight.swing.active() || spar::slap(fight.seq.move))social::say(k,encounter::Offended,who);
        mind.separation=0;
        mind.blocked = mind.wind = 0;
        r.gesture = -1;
        log("spar: item %d mood %d after %d", i, int(mind.mood), mind.hits);
    }
}

bool spar_hit(uint8_t* lara, const spar::Sequence& seq) {
    int i = seq.locked;
    if (i>=brawl::first) return city_contact(seq); // BRAWL
    if (!spar_person(i)) return false;
    auto it = item_at(i);
    auto a = street_pose(lara), b = street_pose(it);
    if ((!fight.swing.active() && !spar::relative(a,b,i).touches(seq.move)) || !spar_clear(lara,it)) return false;
    auto slot = street::state().slots[i];
    int n = street::state().rigs[slot.oid].n;
    auto data = at<uint8_t*>(anim_at(slot.anim),0);
    if (!data || at<int16_t>(data,18) != n) return false;
    auto& reaction = bodies[i].reaction;
    for (size_t k = 0; k < g_npc.size(); ++k) {
        if (g_npc[k].item != i) continue;
        int idle = g_npc[k].base + (std::max)(0,g_script.npcs[k].anim_idle);
        if (!read_pose(idle,-1,n,reaction.idle)) return false;
        reaction.base = reaction.idle;
        int anim = at<int16_t>(it,tr1::ITEM_ANIM);
        if (anim == slot.anim) std::memcpy(&reaction.base,data,street::bytes(n));
        else read_pose(anim,at<int16_t>(it,tr1::ITEM_FRAME),n,reaction.base);
        reaction.fromYaw = std::atan2(a.x-b.x,a.z-b.z)-b.yaw;
        reaction.move = seq.move;
        reaction.style=fight.style;
        reaction.age = 0;
        auto& body=bodies[i];
        const auto offset=std::hypot(b.x-a.x,b.z-a.z);
        const float shove=fight.swing.active()?107.f:spar::slap(seq.move)?53.f:0.f;
        body.shiftX=offset>1?shove*(b.x-a.x)/offset:0;
        body.shiftZ=offset>1?shove*(b.z-a.z)/offset:0;
        spar_alert(lara,i,false);
        bool kick = seq.move == spar::Kick, low = seq.move == spar::Body;
        int hits = seq.hits+1;
        if (kick) {
            auto& s = bodies[i];
            // The same per-actor physics as traffic. Leave HP and the quest intact, then get up.
            float d = std::hypot(b.x-a.x,b.z-a.z);
            if(d<1.f)return false;
            const float spin=fight.style==spar::RoundKick?.23f:0.f;
            const float du=(b.x-a.x)/d,dv=(b.z-a.z)/d,norm=std::sqrt(1+spin*spin);
            street::Contact push{(du+spin*dv)/norm,(dv-spin*du)/norm,fight.style==spar::SideKick?64.f:56.f,1};
            s.target = reaction.idle;
            s.body.startPose(street::state().rigs[slot.oid],reaction.base,push,b.yaw);
            s.down = true;
            s.guard = 24;
            s.age = 0;
            s.source = -1;
            s.reaction = {};
            s.mind.mood = spar::Return;
            s.mind.life = 200;
            s.mind.wind = 0;
            update_body(it,i,s);
            fight.finish = hits;
        }
        bool audio = sound::play(kick ? "spar_kick" : low ? "spar_body" : spar::slap(seq.move) ? "spar_slap" : "spar_jab");
        camera_kick(kick ? 1.26 : low ? .79 : spar::slap(seq.move) ? .54 : .37);
        log("spar: %s contact %d item %d combo %d sound %d",spar::names[seq.move],seq.tick,i,hits,int(audio));
        return true;
    }
    return false;
}

void spar_prompt() {
    auto q = fight.seq;
    if (fight.finish) return ui_prompt(std::to_wstring(fight.finish)+L" HIT    K.O.",-1,-1);
    const auto& def=fight.defence;
    const bool korean=!_wcsicmp(g_lang,L"ko");
    if (!q.hits) {
        if (def.reply) return ui_prompt(korean ? L"\ubc18\uaca9" : L"COUNTER",18-def.reply,18,0x7ffffu);
        if (def.warning && def.span<32 && q.move==spar::Guard) {
            const uint32_t mask=((1u<<6)-1)<<((std::max)(0,def.span-5));
            return ui_prompt(korean ? L"\uac77\uae30   \ud754\ub824\ub0b4\uae30" : L"WALK   PARRY",
                             def.span-def.warning,def.span,mask);
        }
        if (fight.notice) return ui_prompt(korean ? L"\ubc29\uc5b4" : L"BLOCK",-1,-1);
        return ui_prompt(L"");
    }
    std::wstring label = std::to_wstring(q.hits) + L" HIT";
    const bool ko = !_wcsicmp(g_lang,L"ko");
    if (fight.answering && q.hits==1) label += ko ? L"   \ubc18\uaca9" : L"   COUNTER";
    else if (q.hits==4 || (q.hits==2 && q.rhythm==spar::Even))
        label += ko ? L"   \ub9c8\ubb34\ub9ac" : L"   FINISH";
    else if (q.window() == spar::Quick) label += ko ? L"   \ube60\ub974\uac8c" : L"   QUICK";
    else if (q.window() == spar::Even) label += ko ? L"   \uc815\ubc15" : L"   STEADY";
    int beat = q.beat;
    uint32_t windows = 0;
    for (q.beat = 0; q.beat <= q.end(); ++q.beat)
        if (q.window() != spar::Open) windows |= 1u << q.beat;
    ui_prompt(label,beat,q.end(),windows);
}

void spar_recoil(uint8_t* lara) {
    if (fight.recoil<0) return;
    const char* names[]={"recoil.jab","recoil.cross","recoil.hook"};
    const auto clip=poses::bank().find(0,names[fight.recoil]);
    if (!clip || clip->at(0).n!=15 || fight.age>=clip->size() || fight.busy ||
        !spar_free(lara) || (raw_input_flags()&0x1f3f)) {
        fight.recoil=-1;
        return;
    }
    constexpr int scratch=1409;
    auto a=anim_at(scratch);
    auto data=at<uint8_t*>(a,0);
    if (!data || at<int16_t>(a,tr1::ANIM_STATE)!=tr1::AS_STOP ||
        at<int16_t>(a,tr1::ANIM_FRAME_END)!=0 || at<int16_t>(data,18)!=15) {
        fight.recoil=-1;
        return;
    }
    const auto& f=clip->at(fight.age++);
    std::memcpy(data,&f,80);
    std::memcpy(data+80,&f,80);
    npc_set_anim(lara,scratch);
}
void walking_strike(uint8_t* lara) {
    auto& swing=fight.swing;
    if(!walking_free(lara)){end_swing();return;}
    swing.advance();
    if(!swing.active()){end_swing();return;}
    if(swing.age==spar::contact[swing.move]-3)sound::play("spar_swish");
    if(!swing.contact())return;
    spar::Sequence q;
    q.start(swing.move);
    q.tick=swing.age;
    q.locked=walk_candidate(lara,true);
    fight.style=spar::Original;
    const bool hit=q.locked>=0 && spar_hit(lara,q);
    if(cfg_testing())log("street: walking contact intended %d actual %d",swing.intended,hit?q.locked:-1);
    if(hit){street::state().partner=q.locked>=brawl::first?-1:q.locked;return;} // BRAWL
    const int i=swing.intended;
    if(!spar_person(i) || !spar_clear(lara,item_at(i)))return;
    auto& s=bodies[i];
    if(s.mind.mood!=spar::Calm || s.attention.remaining || s.reaction.move!=spar::Rest)return;
    const auto p=street_pose(lara),b=street_pose(item_at(i));
    if(std::hypot(p.x-b.x,p.z-b.z)>850 || std::fabs(p.y-b.y)>160)return;
    for(size_t k=0;k<g_npc.size();++k)if(g_npc[k].item==i && !g_npc[k].walking && !g_npc[k].turning){
        const auto who=social::traits(i,g_script.npcs[k]);
        s.personal.offend(1);
        s.personal.impact=30;
        social::commotion(i);
        social::react(k,who.courage>58?encounter::Guard:encounter::Duck,
            encounter::measure(p,p,b,true,false,false),who,b);
        break;
    }
}
void spar_tick(uint8_t* lara) {
    if (!spar_ready()) return;
    if (fight.grace && !--fight.grace) fight.flinch=-1; // BRAWL
    if (fight.notice) --fight.notice;
    fight.defence.step(fight.busy && fight.aim && fight.seq.move==spar::Guard && !fight.seq.hits,
                       (raw_input_flags() & tr1::IN_SLOW)!=0);
    city_incoming(lara); // BRAWL
    if (fight.alarm) --fight.alarm;
    if (!g_scene.on && !g_run.on && !fight.alarm && at<int16_t>(tr1::lara_info(),tr1::INFO_RIGHT_FLASH) > 0) {
        spar_alert(lara,-1,true);
        fight.alarm = 24;
    }
    if(fight.swing.active()){walking_strike(lara);return;}
    if (!fight.busy) return;
    if (!spar_free(lara)) { spar_stop(lara); return; }
    auto& q = fight.seq;
    auto t = spar_find(lara);
    if (fight.hint >= 0 && t.item != fight.hint) { spar_stop(lara); return; }
    int oldHits = q.hits;
    const bool counter=fight.press && fight.defence.answer(t.item);
    bool impact=false;
    if (counter) {
        fight.answering=true;
        q.choose(spar::Body,t);
        log("spar: riposte item %d",t.item);
    } else impact=q.step(fight.aim,fight.press,t);
    if(!q.tick && q.striking()){
        fight.style=street::state().cabinBytes?
            spar::variation(q.move,q.rhythm,q.hits,fight.answering):spar::Original;
        if(cfg_testing())log("spar: technique %d rhythm %d move %d",int(fight.style),int(q.rhythm),int(q.move));
    }
    if (!q.hits && !q.weaving() && !q.striking()) fight.answering=false;
    if (oldHits && !q.hits) log("spar: chain ended");
    if (q.move == spar::Rest) { spar_stop(lara); return; }
    if ((q.weaving() || (q.striking() && q.tick <= spar::contact[q.move])) && q.locked >= 0 &&
        !spar_approach(lara,q.locked,q)) {
        if (q.weaving()) { spar_stop(lara); return; }
        q.locked = -1;
    }
    // During a paired move, the approach sweep and npcs_push own the spacing.
    const int partner=q.weaving() || q.striking() ? q.locked : t.item;
    street::state().partner=partner>=brawl::first?-1:partner; // BRAWL
    int a = spar::first + q.move;
    if(q.striking() && fight.style!=spar::Original && street::state().cabinBytes)
        a=spar::firstStyle+int(fight.style)-1;
    auto rec = anim_at(a);
    if (at<int16_t>(rec,tr1::ANIM_STATE) != tr1::AS_STOP || at<int16_t>(rec,tr1::ANIM_FRAME_END) != spar::length[q.move]-1) {
        spar_stop(lara);
        return;
    }
    at<int16_t>(lara,tr1::ITEM_ANIM) = int16_t(a);
    at<int16_t>(lara,tr1::ITEM_FRAME) = int16_t(q.tick);
    if (q.move==spar::Guard && fight.defence.active) {
        // Only borrow the upper-body slip. The approach mover stays off during defence.
        const int side=t.bearing>0 ? spar::WeaveLeft : spar::WeaveRight;
        at<int16_t>(lara,tr1::ITEM_ANIM)=int16_t(spar::first+side);
        at<int16_t>(lara,tr1::ITEM_FRAME)=int16_t(7-fight.defence.active);
    }
    spar::follow(spar::shown(), q.move, q.tick); spar::shown().told = true;       // (facing.cpp lays the stance over it)
    if (!q.tick && q.move != spar::Guard) log("spar: %s item %d", spar::names[q.move], q.locked);
    if (q.weaving() && q.tick == 0) sound::play("spar_step");
    if (q.striking() && q.tick == spar::contact[q.move]-3) sound::play("spar_swish");
    if (impact) {
        bool hit = spar_hit(lara,q);
        q.confirm(hit,fight.aim);
        if (!hit) log("spar: miss");
    }
    if (q.move != spar::Kick) fight.finish = 0;
    if (!fight.finish && partner<brawl::first) spar_view(lara,partner); // BRAWL
}

// Map the same watch, run and counter gestures to the model's own joint layout.
// Drive the 19-key walking cycle by distance even when a short approach
// decelerates. Hold the original stance at the start and end of a walk.
bool stroll_pose(int oid,street::Frame& frame,float travel,float remaining) {
    auto clip=poses::bank().find(oid,"daily.stroll");
    if(!clip || !clip->loop || clip->frames.front().n!=frame.n)return false;
    const float w=std::fmin(1.f,std::fmin(travel,remaining)/94.f);
    const auto key=clip->sample(std::fmod(travel,740.f)*clip->size()/740.f);
    const auto stand=frame;
    street::blend(frame,stand,key,w*w*(3-2*w));
    return true;
}
void spar_pose(const street::Rig& rig, street::Frame& f, const spar::Mind& mind, bool walking, bool tray=false) {
    using namespace street;
    const bool fleeing = mind.mood == spar::Flee;
    const float stride = walking ? std::sin(mind.travel * (fleeing ? .00857f : .010f)) : 0;
    float punch = mind.wind ? spar::ease((mind.wind - 5.f)/5) * (1-spar::ease((mind.wind-11.f)/8)) : 0;
    Mat world[27];
    V joints[27]{};
    for (int i = 0; i < rig.n; ++i) {
        Mat parent = i ? world[rig.bones[i].parent] : Mat{};
        if (i) {
            auto b = rig.bones[i];
            joints[i] = joints[b.parent] + parent * V{float(b.x),float(b.y),float(b.z)};
        }
        Mat r = parent * decode(f.rot[i]);
        for (int arm : {7,10}) {
            if (tray) break;
            if (i != rig.joint[arm] && i != rig.joint[arm+1]) continue;
            int side = joints[rig.joint[arm]].x >= 0 ? 1 : -1;
            float extent = side == 1 ? punch : 0;
            int child = -1;
            V goal;
            if (i == rig.joint[arm]) {
                child = rig.joint[arm+1];
                goal = {side*.45f,.82f-extent,.49f+extent};
                if (fleeing || mind.mood == spar::Return) goal = {side*.24f,1,stride*side};
                if (mind.mood == spar::Watch) goal = {side*.4f,1,.18f};
            } else if (i == rig.joint[arm+1]) {
                child = rig.joint[arm+2];
                goal = {-side*.34f,-.85f+extent*.76f,.54f+extent};
                if (fleeing) goal = {0,.48f,1};
                if (mind.mood == spar::Return) goal = {0,1,.45f};
                if (mind.mood == spar::Watch) goal = {-side*.23f,-.4f,1};
            }
            if (child >= 0 && rig.bones[child].parent == i) {
                auto bone = rig.bones[child];
                r = swing(r * V{float(bone.x),float(bone.y),float(bone.z)},goal) * r;
            }
        }
        if (walking) {
            float angle = 0;
            if (i == rig.joint[1]) angle = stride*.55f;
            if (i == rig.joint[4]) angle = -stride*.55f;
            if (i == rig.joint[2] || i == rig.joint[5])
                angle = -.49f*std::fmax(0.f, i == rig.joint[2] ? -stride : stride);
            if (angle) r = decode((uint32_t(std::lround(angle*512/pi)) & 1023)<<20) * r;
        }
        world[i] = r;
        f.rot[i] = encode(parent.inv()*r);
    }
}

bool spar_reaction(size_t k, uint8_t* it, uint8_t* lara) {
    using namespace spar;
    auto& npc = g_npc[k];
    int i = npc.item;
    if (i < 0 || i >= street::capacity) return false;
    auto& s = bodies[i];
    auto& mind = s.mind;
    auto& reaction = s.reaction;
    if (mind.mood == Calm && reaction.move == Rest) return false;
    // Returning from a civilian sidestep or a conversation also works with sparring off.
    const bool escaping=street::driver(i) && mind.mood==Flee && mind.fromIncident;
    if ((!spar_ready() && mind.mood!=Return && !escaping) || !spar_person(i)) return false;
    auto slot = street::state().slots[i];
    const auto& rig = street::state().rigs[slot.oid];
    const auto& def = g_script.npcs[k];
    const int idle = npc.base + (std::max)(0,def.anim_idle);
    auto stop = [&]() {
        mind = {};
        reaction = {};
        npc.route_moving = false;
        npc.route_anim = 0;
        if (at<int16_t>(it,tr1::ITEM_ANIM) == slot.anim) npc_set_anim(it,idle);
        return false;
    };
    if (g_scene.on || g_run.on || npc.walking || npc.turning || npc.gesture >= 0) return stop();
    if (fight.seq.holds(i)) {
        auto& angle = at<int16_t>(it,tr1::ITEM_ROT_Y);
        auto player = street_pose(lara), person = street_pose(it);
        angle = turn_toward(angle,yaw_to(player.x-person.x,player.z-person.z),0x680);
    }
    if (reaction.move != Rest) {
        if(reaction.age<9 && (s.shiftX || s.shiftZ)){
            const float d=ease((reaction.age+1.f)/9)-ease(reaction.age/9.f);
            social::step(k,it,lara,s.shiftX*d,s.shiftZ*d);
        }
        reaction.pose(rig,s.body.out);
        update_body(it,i,s);
        if (++reaction.age >= reaction.duration()) reaction = {};
        return true;
    }
    auto output = at<uint8_t*>(anim_at(slot.anim),0);
    if (!output || at<int16_t>(output,18) != rig.n || !read_pose(idle,-1,rig.n,s.body.out)) return stop();
    auto a = street_pose(lara), b = street_pose(it);
    auto& yaw = at<int16_t>(it,tr1::ITEM_ROT_Y);
    int16_t& hp = at<int16_t>(lara,tr1::ITEM_HITPOINTS);
    // The engine also pushes the player out of an animation's draw box.
    // Keep the actor's standing footprint while hands, knees and shoulders move.
    const street::Frame stand=s.body.out;
    auto motion = [&](const char* name) -> const poses::Clip* {
        auto p=poses::bank().find(slot.oid,name);
        return p && p->frames.front().n==rig.n ? p : nullptr;
    };
    if (fight.seq.holds(i)) {
        mind.wind = 0;
        if (auto p=motion("spar.guard")) s.body.out=p->at(mind.gait++);
        else spar_pose(rig,s.body.out,mind,false);
        std::memcpy(s.body.out.bounds,stand.bounds,sizeof(stand.bounds));
        update_body(it,i,s);
        return true;
    }
    int thief_owner = -1, thief_veh = -1;
    const bool theft_here = veh_rt::theft_owner_hostile(&thief_owner, &thief_veh) && (i == thief_owner);
    if (theft_here && mind.mood == spar::Calm) {
        mind.mood = spar::Rush;
        mind.life = 260;
        mind.wind = 0;
    }
    if (--mind.life <= 0 || (mind.hostile() && (hp <= 0 || (!theft_here && bike_riding()) || std::fabs(a.y-b.y) > 650))) {
        // A displaced driver has no patrol post to return to. Stay clear of
        // the carriageway after fleeing instead of walking back into traffic.
        if (escaping) {
            // Let the ordinary look controller turn back gradually.
            npc.home_yaw=yaw_to(mind.dangerX-b.x,mind.dangerZ-b.z);
            s.pace={};
            return stop();
        }
        if (mind.mood == Return) return stop();
        mind.mood = Return;
        mind.life = 220;
        mind.wind = 0;
    }
    bool home = mind.mood == Return, flee = mind.mood == Flee;
    const bool escape=flee && mind.fromIncident;
    float dx = (home ? mind.x : escape ? mind.dangerX : a.x) - b.x;
    float dz = (home ? mind.z : escape ? mind.dangerZ : a.z) - b.z;
    float d = std::hypot(dx,dz);
    if (theft_here && mind.hostile() && d <= 520.0f) {
        veh_rt::theft_owner_pull_out(lara);
    }
    if (home && d <= 24) {
        npc_move(it,i,mind.x,mind.z);
        yaw = mind.yaw;
        return stop();
    }
    int16_t face = yaw_to(dx,dz);
    int16_t want = int16_t(face + (flee ? 32768 : 0));
    if (mind.blocked >= 3) want = int16_t(want + (i%2 ? 1 : -1)*0x3100);
    yaw = turn_toward(yaw,want,0xb00);
    int off = std::abs(int(int16_t(want-yaw)));
    if (mind.cooldown) --mind.cooldown;
    if(mind.hostile() && !mind.wind && d>920 && !fight.seq.holds(i) && !fight.aim){
        if(++mind.separation>=(mind.mood==Rush?80:27)){
            if(d<2180 && spar_clear(it,lara))social::say(k,encounter::Disengage,social::traits(i,def));
            mind.mood=Return;mind.life=190;mind.wind=0;
            if(cfg_testing())log("street: %d disengaged",i);
            s.pace={};
            return true;
        }
    } else mind.separation=0;
    bool walk = false;
    if (!mind.wind && (flee || home || (mind.hostile() && d > 345)) && off < 0x1600) {
        float angle = yaw * street::pi / 32768;
        const float cruise = flee ? 56.f : home ? 32.f : mind.mood == Rush ? 47.f : 23.f;
        float speed = s.pace.advance(cruise, flee ? 1e6f : home ? d : d-317.f);
        int x = int(std::lround(b.x+speed*std::sin(angle))), z = int(std::lround(b.z+speed*std::cos(angle)));
        bool clear = patrol_clear(it,def,x,z) && !estate_car_blocks(x,int(b.y),z,175,int(b.x),int(b.z));
        for (const auto& other : g_npc) {
            if (!clear || other.item == i || !spar_person(other.item)) continue;
            auto p = street_pose(item_at(other.item));
            if (std::fabs(p.y-b.y) < 700 && step_blocked(b.x,b.z,x,z,p.x,p.z,314)) clear = false;
        }
        walk = clear && npc_move(it,i,x,z);
        if (walk) mind.travel+=std::hypot(x-b.x,z-b.z);
        mind.blocked = walk ? 0 : (mind.blocked+1)%12;
    }
    if (!walk) s.pace={};
    if (mind.hostile() && !mind.wind && !mind.cooldown && d <= 345 && off < 0x900 && spar_clear(it,lara))
    {
        mind.wind = 1;
        const int count=motion("spar.uppercut") && motion("spar.swing") ? 5 : 3;
        mind.choice=(i+mind.strikes*(count==5?3:1))%count;
        ++mind.strikes;
    }
    const char* attacks[]={"spar.jab","spar.cross","spar.hook","spar.uppercut","spar.swing"};
    const auto clip=mind.wind ? motion(attacks[mind.choice]) : nullptr;
    const int impact=clip ? clip->contact+1 : 10;
    if (mind.wind) {
        if (mind.wind==1 && cfg_testing() && clip)
            log("motion: item %d %s (%d frames, contact %d)",i,attacks[mind.choice],clip->size(),impact);
        const bool facing=std::fabs(spar::relative(a,b,i).bearing)<1.3f;
        if (facing && d<367 && !fight.grace && !fight.defence.recovery)
            fight.defence.warn(impact-mind.wind,impact);
        if (mind.wind == impact-3) sound::play("spar_swish");
        if (mind.wind == impact && !fight.grace && d < 367 && std::abs(int(int16_t(face-yaw))) < 0x1000 &&
            std::fabs(b.y-a.y) <= 120 && spar_clear(it,lara) && lara_free(lara) && !bike_riding()) {
            const bool guard = fight.seq.move == Guard && facing;
            const bool parried=guard && fight.defence.parry(i,facing);
            if (parried) {
                sound::play("spar_step");
                camera_kick(.18);
                log("spar: parried item %d health %d",i,int(hp));
            } else if (guard) fight.notice=10;
            int damage = parried ? 0 : guard ? 4 : mind.mood == Rush ? 58 : 28;
            if (!god_mod.on) hp = int16_t((std::max)(mind.mood == Rush ? 0 : 1,int(hp)-damage));
            fight.grace = 22;
            if (!guard && hp>0) {fight.recoil=mind.choice==3?0:mind.choice==4?2:mind.choice;fight.age=0;}
            if (!parried) {
                sound::play(guard ? "spar_jab" : "spar_body");
                camera_kick(guard ? .29 : .85);
            }
            log("spar: counter item %d guard %d health %d",i,int(guard),int(hp));
        }
    }
    const auto guard=mind.hostile() ? motion(walk?"spar.advance":"spar.guard") : nullptr;
    if(mind.mood==spar::Watch && mind.hits){
        const float t=1.f-mind.life/94.f;
        street::gesturePose(s.body.out,stand,rig,t<.5f?street::Flinch:street::KeepBack,
                            t<.5f?2*t:2*t-1,i%2?1:-1,street::carriesTray(slot.oid));
    }
    else if (clip) s.body.out=clip->at(mind.wind-1);
    else if (guard && !mind.wind) s.body.out=walk?guard->sample(mind.travel/33.f):guard->at(mind.gait++);
    else if(!home || !walk || !stroll_pose(slot.oid,s.body.out,mind.travel,d))
        spar_pose(rig,s.body.out,mind,walk,street::carriesTray(slot.oid));
    std::memcpy(s.body.out.bounds,stand.bounds,sizeof(stand.bounds));
    if (mind.wind && ++mind.wind > (clip?clip->size():19)) {
        mind.wind = 0;
        mind.cooldown = mind.mood == Rush ? 13 : 33;
    }
    update_body(it,i,s);
    return true;
}
