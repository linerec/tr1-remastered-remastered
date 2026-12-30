// Included by city_closed.inl under the rooms lock.
namespace st=stage;
struct Fixture {
    int model=-1,token=-1;
    int shut=-1,open=-1,handle=-1;  // of a machine: without its handle, which turns by itself
    const wild::Row* gate=nullptr;
    float turn=0,slip=0;            // a machine: its handle, the token on its way into the slot
    std::string prompt;
    bool wheel=false,spring=false;  // spring: a button or a chain, back by itself
    const wild::Row* arm=nullptr;   // the part that moves, and its row in the book
    int slot=-1;
    wild::P palm{};                 // where her hand lies on it at rest
};
struct StageGame {
    std::vector<int> uses;
    std::vector<Fixture> props;
    std::wstring path;
    ULONGLONG retry=0;
    int reach=-1,wait=0,animation=-1,contact=0,first=0,frames=1;
    int phase=0,clip=-1,blocked=0;       // 0 stepping up to it, 1 putting something in, 2 the hand on it
    float from=0;
    bool used=false;
    int packs=-1,fall=0,cut=-1;
    int tin=-1,spark=-1,handTin=-1,lesson=0,readyIn=0,putBack=0;
    bool pressed=false,aimed=false;
    int testKey=0;                  // ticks the test channel holds the signal key
    beasts::V palm,aim;
    st::Spot dest;
    bool inspector=false,calm=false;       // calm: a test of the switches alone
    unsigned legacy=0;
} game62;

#include "stage_hand.inl"

int count62(int item) {
    return reinterpret_cast<int(__fastcall*)(int)>(g_base+tr1::RVA_INV_REQUEST)(item);
}
bool gun62(int object) {
    if (count62(object)>0) return true;
    // Like giveall, check the inventory. AddItem returns zero for a new gun.
    reinterpret_cast<int(__fastcall*)(int)>(g_base+tr1::RVA_INV_ADD_ITEM)(object);
    if (count62(object)<=0) return false;
    const bool pair=object==tr1::O_PISTOLS;
    auto& r=st::current();
    r.p.guns|=uint8_t(pair?1:2);
    r.dirty=true;
    lara_hd_tick(0,count62);
    auto* ifc=*reinterpret_cast<uint8_t**>(g_base+tr1::RVA_IFACE_PTR);
    auto* info=tr1::lara_info();
    if (ifc && at<int16_t>(info,tr1::INFO_GUN_STATUS)<=1) {
        auto* gear=ifc+tr1::IFACE_HANDS;
        if (!gear[0] && !gear[1]) {
            if (pair && !gear[2] && !gear[3]) gear[2]=gear[3]=1;
            if (!pair && !gear[4]) gear[4]=3;
        }
    }
    return true;
}
bool belt62(int n) {
    if (n==st::Pistols) return gun62(tr1::O_PISTOLS);
    if (n<0 || n>=st::Pistols) return false;
    if (n==st::Shells && !gun62(tr1::O_SHOTGUN)) return false;
    const int objects[]={tr1::O_MEDI,tr1::O_BIGMEDI,tr1::O_SG_AMMO,tr1::O_MAG_AMMO,tr1::O_UZI_AMMO};
    const uint32_t ammo[]={0,0,tr1::INFO_SHOTGUN_AMMO,tr1::INFO_MAGNUM_AMMO,tr1::INFO_UZI_AMMO};
    const auto carried=[&]() { return count62(objects[n])+(ammo[n]?at<int32_t>(tr1::lara_info(),ammo[n]):0); };
    const int before=carried();
    const auto add=reinterpret_cast<int(__fastcall*)(int)>(g_base+tr1::RVA_INV_ADD_ITEM);
    const int result=add(objects[n]);
    return result!=0 || carried()>before;
}
void cue62(const char* name,st::Spot p,float gain) {
    kc::Output out;
    out.cue(name,{p.x,p.y,p.z},gain);
    line62.sound.cues(out);
}
#include "charge_game.inl"
void effect62(const st::Action& a,st::Spot pos) {
    switch (a.verb) {
    case st::Sound: cue62(a.name.c_str(),pos,.56f); break;
    case st::Say: {
        const auto it=g.words.find(a.name);
        if (it!=g.words.end()) {
            const auto& text=ko()?it->second.second:it->second.first;
            if (g.line_left<=0 || g.line!=text) tell(text,long_enough(text));
        }
        break;
    }
#ifdef STAGE_MOVES
    case st::Crumble: wild::crumble(a.name.c_str()); break;
#endif
#ifdef STAGE_BEASTS
    case st::Beast: {
        if (quiet_underground() || game62.calm) break;
        const float p[]={pos.x,pos.y,pos.z};
        line62.sound.warn();
        const int rats=a.ticks==beasts::Rat && a.group>1? (14+a.group-1)/a.group:0;
        beasts::wake(beasts::Kind(a.ticks),int(a.value),p,pos.yaw,rats);
        break;
    }
    case st::Calm: beasts::calm(beasts::Kind(a.id)); break;
#endif
    default: break;
    }
}
void keepStage62() {
    auto& run=st::current();
    if (!run.ready || !run.dirty || game62.path.empty() || kept::second() || GetTickCount64()<game62.retry) return;
    st::Progress head;
    run.save(head);
    run.dirty=!kept::write(game62.path,&head,sizeof head,run.slots.data(),run.slots.size()*sizeof(st::Slot));
    if (run.dirty) game62.retry=GetTickCount64()+2500;
}
void closeStage62() {
    clearSignals62();
    keepStage62();
    keys::bind(keys::Signal,keys::OnPad|keys::WithBack);
    st::ring().held=0;
    st::current()=st::Run{};
    game62=StageGame{};
}
void loadStage62(const std::wstring& dir) {
    auto& run=st::current();
    auto& s=line62.story;
    if (!run.ready) return;
    std::vector<uint8_t> data;
    game62.path=dir+L"\\Kingsmere-stage.bin";
    int was=0;
    const auto found=kept::read(game62.path,data,4*1024*1024,[&](const std::vector<uint8_t>& v) {
        if (v.size()>=8) {
            uint32_t h[2];
            std::memcpy(h,v.data(),8);
            if (h[0]==run.p.magic && h[1]>1) return kept::Later;
        }
        return run.valid(v.data(),v.size())?kept::Whole:kept::Broken;
    },&was);
    if (found==kept::NotOurs) game62.path.clear();
    // Keep the original file usable even after going back to an old pack.
    game62.legacy=s.saved.flags&unsigned(kc::Green|kc::Left);
    s.saved.flags&=~unsigned(kc::Green|kc::Left);
    if (found==kept::Good && run.load(data.data(),data.size())) {
        run.dirty=was==1;
        if (run.has(st::Ticket)) s.saved.flags|=kc::Ticket;
        if (run.p.found&st::bit(st::Lamp)) s.saved.flags|=kc::Loan;
        if (run.flag(st::Green)) s.saved.flags|=kc::Green;
        if (run.flag(st::Done)) { s.saved.flags|=kc::Left; lamp_kept::give(); }
    } else {
        // Keep the old clerk, ticket, holes, finds and lamp. A cleared old
        // signal finished only the middle. It must not call this train.
        run.dirty=true;
    }
    s.gates=run.p.gates;
}
bool testStage62(const char* cmd) {
    if (!cfg_testing()) return false;
    const st::View text=cmd;
    const auto cut=text.find(' ');
    const auto op=text.substr(0,cut),arg=cut==text.npos?st::View{}:text.substr(cut+1);
    if (op!="list" && op!="set" && op!="give" && op!="at" && op!="calm" && op!="throw") return false;
    const std::lock_guard<std::mutex> hold(gate);
    auto& r=st::current();
    if (!r.ready) { log("stage: no RULE"); return true; }
    if (op=="calm") game62.calm=true;
    else if (op=="throw") game62.testKey=arg.empty()?2:atoi(std::string(arg).c_str());
    else if (op=="give") {
        const int key=st::thing(arg);
        if (key<0) return false;
        r.give(key,r.her);
        if (key==st::Lamp) line62.story.saved.flags|=kc::Loan;
        if (key==st::Ticket) line62.story.saved.flags|=kc::Ticket;
    } else if (op=="set") {
        const int id=r.book.flag(arg);
        if (id<0) return false;
        r.set(id,true);
    } else if (op=="at") {
        constexpr const char* targets[]={"","kc_walk","kc_shed","kc_storm","kc_bath","kc_river","kc_coats","kc_throat","kc_wait"};
        if (arg.size()!=1 || arg[0]<'1' || arg[0]>'8') return false;
        const int index=arg[0]-'0';
        const int id=r.book.room(targets[index]);
        if (id<0 || !g.room[id].house) return false;
        game62.cut=id;
        const auto* plan=g.room[id].plan;
        game62.dest={0,0,-plan->d*.5f};
        for (int i:r.book.rooms[id].rows) {
            const auto& a=r.book.rows[i];
            if (a.kind!=st::Kind::Mark) continue;
            if (!a.name.compare(0,3,"cp_")) { game62.dest=a.p; break; }
            if (!a.name.compare(0,5,"neck_")) {
                game62.dest=a.p;
                game62.dest.x-=.75f*sinf(a.p.yaw);
                game62.dest.z-=.75f*cosf(a.p.yaw);
                game62.dest.yaw+=kPi;
            }
        }
        if (index==1) game62.dest={-31.06f,0,-8.84f,kPi/2};
        if (index==6) game62.dest={-26,0,-12.52f,kPi/2};
        if (index==8) game62.dest={0,0,-14,kPi};
    }
    log("stage: section %d gates %u found %x held %x secrets %x cp %s",r.section(),r.p.gates,r.p.found,r.p.held,r.p.stats.secrets,r.p.room);
    for (int i=0;i<st::kThings;++i) if (r.has(i)) log("stage: have %s",st::names[i]);
    for (int i=0;i<int(r.book.flags.size());++i) if (r.flag(i)) log("stage: set %s",r.book.flags[i].c_str());
    return true;
}
void fixtures62(st::Run& r) {
    const char* stock[]={"small","large","shells","magnum","uzi","pistols","charge"};
    g.words["do_sp_charge"]={L"Take signal charges",L"\uc2e0\ud638\ud0c4 \ucc59\uae30"};
    g.words["do_sp_pistols"]={L"Take the railway pistols",L"\ucca0\ub3c4 \uacbd\ucc30 \uad8c\ucd1d \ucc59\uae30"};
    game62.props.resize(r.book.rows.size());
    for (int i=0;i<int(r.book.rows.size());++i) {
        auto& a=r.book.rows[i];
        if (a.kind!=st::Kind::Use) continue;
        auto& f=game62.props[i];
        const bool sw=!a.name.compare(0,3,"sw_");
        if (!sw && !a.machine && a.key<0 && a.supply<0 && a.secret<0) {
            bool used=false;
            for (int j:r.book.rooms[a.room].rules) {
                const auto& rule=r.book.rules[j];
                if (rule.on==st::Use && rule.id==i) used=true;
            }
            if (!used) continue;
        }
        game62.uses[a.source]=i;
        const auto y=r.book.find(a.name,st::Kind::Mark,a.room,true);
        if (y>=0) a.p.yaw=r.book.rows[y].p.yaw;
        std::string model;
        f.prompt="do_"+a.name;
        const bool custom=g.words.count(f.prompt)!=0;
        if (a.machine) {
            model="kt_machine";
            f.token=roomgl::model(("kt_token"+std::to_string(a.machine)).c_str());
            f.shut=roomgl::model("kt_locked"); f.open=roomgl::model("kt_unlocked"); f.handle=roomgl::model("kt_handle");
            if (!custom) f.prompt="do_sg";
        } else if (a.secret>=0) {
            model="kt_brolly"+a.name.substr(3); if (!custom) f.prompt="do_ss";
        } else if (a.supply>=0) {
            model="kt_"+std::string(stock[a.supply]);
            if (!custom) f.prompt="do_sp_"+std::string(stock[a.supply]);
        } else if (a.key>=0) model="kt_"+a.name.substr(3);
        else if (sw) {
            model="ks_"+a.name.substr(3);
            f.wheel=a.name.find("valve")!=a.name.npos || a.name.find("wheel")!=a.name.npos || a.name.find("hatch")!=a.name.npos;
            if (!custom) f.prompt=f.wheel?"do_sw_turn":"do_sw";
        }
        if (!model.empty() && r.book.find(model,st::Kind::Work,a.room,true)<0) f.model=roomgl::model(model.c_str());
    }
    auto& ring=st::ring();
    const std::lock_guard<std::mutex> hold(ring.lock);
    for (int i=0;i<st::kThings;++i) {
        const std::string key=st::names[i];
        const auto& name=g.words["name_"+key];
        const auto& line=g.words["line_"+key];
        ring.name[i][0]=name.first; ring.name[i][1]=name.second;
        ring.line[i][0]=line.first; ring.line[i][1]=line.second;
    }
}
void openStage62(size_t count) {
    st::channel()=testStage62;
#ifndef STAGE_BEASTS
    st::fired()=st::shot;
#endif
    size_t length=0;
    const auto* raw=g.file->get<char>("RULE",length);
    if (!raw || !length) return;
    auto& r=st::current();
    auto& b=r.book;
    game62.uses.assign(count,-1);
    for (int j=0;j<int(g.room.size());++j) {
        const auto& plan=*g.room[j].plan;
        b.rooms.emplace_back(name_of(plan.name));
        if (!b.rooms.back().section) continue;
        for (unsigned k=0;k<plan.uses[1];++k) {
            const int index=int(plan.uses[0]+k);
            const auto& u=g.use[index];
            const bool mark=u.reach<0;
            b.rows.push_back({name_of(u.name),j,mark?st::Kind::Mark:st::Kind::Use,
                {u.p[0],u.p[1],u.p[2],mark?(-1000-u.reach)*kPi/180:0},0,1,index});
        }
    }
    size_t n=0;
    const auto* works=g.file->get<wild::Row>("WORK",n);
    for (size_t i=0;i<n;++i) {
        const auto& w=works[i];
        if (unsigned(w.room)>=b.rooms.size() || !b.rooms[w.room].section || !*w.name) continue;
        b.rows.push_back({name_of(w.name),w.room,w.kind==wild::Level?st::Kind::Water:st::Kind::Work,
            {w.a.x,w.a.y,w.a.z,w.yaw},w.a.y,w.b.y,int(i)});
    }
    std::string why;
    if (!r.start({raw,strnlen(raw,length)},why)) {
        log("stage: %s",why.c_str()); closeStage62(); return;
    }
    r.hooks.drive=[](const st::Row& a,float value,bool restore) {
        if (restore) wild::restore(a.room,a.name.c_str(),value);
        else {
            wild::set(a.name.c_str(),value);
            if (a.room==g.here && a.name.compare(0,3,"ka_")==0) cue62("ud_lever",a.p,.34f);
            if (a.room==g.here && a.kind==st::Kind::Work) {
                if (a.name=="kc_table") cue62("ud_table",a.p,.46f);
                else if (a.name=="kc_trolley" || a.name=="kc_crane" || a.name=="k4_hoist") cue62("ud_crane",a.p,.47f);
                else if (a.name=="kc_flood" || a.name=="k5_cage" || a.name.compare(0,3,"kg_")==0) cue62("ud_gate",a.p,.59f);
                else if (a.name=="k3_wheel" || a.name=="k3_net" || a.name=="kp_dam") cue62("ud_paddle",a.p,.51f);
                else if (a.name=="kh_wire" || a.name=="k4_sling") cue62("ud_wire",a.p,.48f);
                else if (a.name=="k5_rotor") cue62("kc_pump",a.p,.46f);
            }
        }
    };
    r.hooks.water=[](const st::Row& a) { return wild::level(a.name.c_str()); };
    r.hooks.belt=belt62;
    r.hooks.armed=[]() { return count62(tr1::O_PISTOLS)>0; };
    r.hooks.effect=effect62;
    r.hooks.bell=[](bool secret,st::Spot p) { cue62(secret?"pd_bell":"df_bell",p,secret?.24f:.56f); };
    game62.tin=roomgl::model("kt_tin");
    game62.handTin=roomgl::model("kt_handtin");
    game62.spark=roomgl::model("kt_spark");
    fixtures62(r);
    levers62(r);
    for (int i=0;i<int(b.rows.size());++i) {
        const auto& a=b.rows[i];
        if (a.isWork() && a.name.compare(0,3,"kg_")==0 && roomgl::model(a.name.c_str())<0) {
            game62.props[i].gate=&works[a.source];
            game62.props[i].model=roomgl::model("kt_gate");
        }
    }
    for (const auto& rule:b.rules) for (const auto& a:rule.actions)
        if (a.verb==st::Beast && a.ticks==4 && b.rooms[rule.room].name=="kc_throat") game62.inspector=true;
    line62.story.staged=true;
    log("stage: %d rules, %d rows",int(b.rules.size()),int(b.rows.size()));
}
int row62(const Use& u) {
    if (game62.uses.empty()) return -1;
    return game62.uses[size_t(&u-g.use)];
}

bool swims62() {
    if (!st::current().ready || !wild::here()) return false;
#ifdef STAGE_MOVES
    if (wild::diving()) return true;
#endif
    return at<int16_t>(tr1::lara_info(),tr1::INFO_WATER_STATUS)!=0;
}
void begin62(int i) {
    if (game62.reach>=0 || charge::arm || game62.readyIn) return;
    auto& r=st::current();
    const auto& a=r.book.rows[i];
    if (a.key<0 && a.secret<0 && a.supply<0 && !r.choice(i)) {
        tell(say("st_locked"),2);
        return;
    }
    game62.reach=i;
    game62.animation=-1;
    game62.wait=80;
    game62.phase=game62.blocked=0;
    game62.used=false;
    const int slot=game62.props[i].slot;
    game62.from=slot>=0 && !r.slots[slot].left?r.slots[slot].target:0;
}
// Find the action in this level's own set. In particular state 39 has
// separate exits to standing and to underwater tread. The first game
// uses the puzzle reach for a high item and the switch for a wall valve.
bool clip62(uint8_t* item,int state,int leave) {
    auto& m=game62;
    auto* anim=*reinterpret_cast<uint8_t**>(g_base+tr1::RVA_ANIMS_PTR);
    for (int k=0;anim && k<160;++k) {
        auto* clip=anim+k*tr1::ANIM_STRIDE;
        if (at<int16_t>(clip,tr1::ANIM_STATE)!=state) continue;
        const int next=at<int16_t>(clip,tr1::ANIM_NEXT_ANIM);
        if (next<0 || next>=200 || at<int16_t>(anim+next*tr1::ANIM_STRIDE,tr1::ANIM_STATE)!=leave) continue;
        const int16_t start=at<int16_t>(clip,tr1::ANIM_FIRST_FRAME);
        const int frames=at<int16_t>(clip,tr1::ANIM_FRAME_END)-start;
        if (frames<8 || frames>150) continue;
        at<int16_t>(item,tr1::ITEM_ANIM)=int16_t(k);
        at<int16_t>(item,tr1::ITEM_FRAME)=start;
        at<int16_t>(item,tr1::ITEM_STATE)=int16_t(state);
        at<int16_t>(item,tr1::ITEM_GOAL)=int16_t(leave);
        at<int16_t>(item,tr1::ITEM_SPEED)=0;
        m.animation=k; m.first=start; m.frames=frames; m.contact=frames/2; m.wait=frames+8;
        return true;
    }
    return false;
}
void used62(int i,const st::Rule* rule) {
    auto& r=st::current();
    const auto& a=r.book.rows[i];
    auto& f=game62.props[i];
    int back=0;
    if (rule) for (const auto& b:rule->actions) if (b.verb==st::Work) back=(std::max)(back,b.ticks);
    if (!r.use(i)) { tell(say(a.supply>=0?"st_full":"st_locked"),2); return; }
    if (a.supply==st::Signals && !r.p.taught) { r.p.taught=1; game62.lesson=210; }
    if (a.name=="kc_signal" || a.name=="kc_ticket" || a.name=="kc_lamp") {
        line62.story.use(a.name.c_str(),{a.p.x,a.p.y,a.p.z});
    }
    if (f.slot>=0 && !f.spring) {   // kept with the works of the stage. One that holds for a while comes back up by itself
        auto& slot=r.slots[f.slot];
        slot.target=slot.target>.5f && !slot.left?0.f:1.f;
        slot.back=0; slot.left=slot.target>0?back:0; slot.value=1;
    }
    if (a.machine) cue62("ud_slot",a.p,.61f);
    else if (a.name=="kc_signal" && line62.story.saved.has(kc::Green)) cue62("ud_five",a.p,.53f);
    else if (a.name.compare(0,3,"sw_")==0) {
        const bool knife=a.name=="sw_fusebox" || a.name=="sw_west" || a.name=="sw_east" || a.name=="sw_cut" ||
            a.name=="sw_litw" || a.name=="sw_lite" || a.name=="sw_spill" || a.name=="sw_relay";
        const bool valve=f.wheel || a.name=="sw_keeper" || a.name=="sw_fill" || a.name=="sw_bleed" ||
            a.name=="sw_drain" || a.name=="sw_weight" || a.name=="sw_equal" || a.name=="sw_bypass";
        cue62(knife?"ud_knife":valve?"ud_valve":"ud_lever",a.p,.55f);
    } else if (a.secret<0) cue62(a.key>=0 || a.supply>=0?"kc_brass":"kc_contact",a.p,.3f);
}
// Let go: a lever half way returns to where it was.
void drop62() {
    auto& m=game62;
    loose62();
    if (m.reach<0) return;
    auto& f=m.props[m.reach];
    if (f.arm && f.slot>=0 && m.phase==2) {
        const auto& r=st::current();
        wild::set(r.book.rows[f.slot].name.c_str(),r.slots[f.slot].target);
    }
    if (!m.used) f.turn=0;
    f.slip=0;
    m.reach=-1;
}
void handle62(uint8_t* item) {
    auto& m=game62;
    auto& r=st::current();
    const int i=m.reach;
    if (i<0) return;
    const auto& a=r.book.rows[i];
    auto& f=m.props[i];
    const float dx=a.p.x-g.lara.x,dz=a.p.z-g.lara.z;
    if (r.here!=a.room || r.dark || --m.wait<=0 || hypotf(dx,dz)>g.use[a.source].reach+.32f) { drop62(); return; }
    const bool swim=swims62(), lever=f.arm || a.machine;
    const int state=at<int16_t>(item,tr1::ITEM_STATE), leave=swim?13:int(tr1::AS_STOP);
    const auto* rule=r.choice(i);
    const bool on=m.from>.5f;
    const auto pull=[&] {
        const float y0=grip62(f,a,on?1.f:0.f).y,y1=grip62(f,a,on?0.f:1.f).y;
        m.clip=a.machine?Token62:swim?Dive62:f.spring && f.arm->a.y==f.arm->b.y?Press62:y1>y0+.04f?Lift62:Pull62;
        m.phase=2;
        // One that is still being held down for a while comes up to meet her hand.
        if (f.slot>=0 && r.slots[f.slot].left) wild::set(r.book.rows[f.slot].name.c_str(),0);
        if (clip62(item,kClips62[m.clip].state,leave)) return true;
        if (cfg_testing()) log("stage: no clip %d for %s",kClips62[m.clip].state,a.name.c_str());
        used62(i,rule);             // a missing clip in a variant of Home must never block a section
        m.used=true;
        drop62();
        return false;
    };
    if (m.phase==0) {
        if ((!swim && (state!=tr1::AS_STOP || (at<uint16_t>(item,tr1::ITEM_FLAGS)&tr1::ITEM_AIRBORNE))) ||
            at<int16_t>(tr1::lara_info(),tr1::INFO_GUN_STATUS)!=0) return;
        const unsigned keys=st::bit(st::KioskKey)|st::bit(st::BoxKey)|st::bit(st::ValveKey)|st::bit(st::ShelterKey);
        if (lever) {
            float face;
            const auto to=place62(f,a,swim,face);
            if (!settle62(item,to,face,swim)) return;
            if (cfg_testing()) log("stage: %s stands %.2f off",a.name.c_str(),hypotf(to.x-g.lara.x,to.z-g.lara.z));
            // The first time the thing it wants goes in.
            if (f.arm && !swim && rule && rule->needs && !r.slots[i].value &&
                clip62(item,rule->needs&keys?42:43,leave)) { m.phase=1; return; }
            pull();
            return;
        }
        const bool take=a.key>=0 || a.secret>=0 || a.supply>=0;
        const int want=swim?39:take?(a.p.y-g.lara.y>.62f?43:39):rule && (rule->needs&keys)?42:43;
        if (hypotf(dx,dz)>.1f) {
            const auto& h=*g.room[g.here].house;
            at<int16_t>(item,tr1::ITEM_ROT_Y)=int16_t(street_yaw(h,atan2f(dx,dz))*32768/kPi);
        }
        m.phase=2; m.clip=-1;
        if (clip62(item,want,leave) || clip62(item,39,leave)) return;
        if (cfg_testing()) log("stage: no clip %d for %s",want,a.name.c_str());
        used62(i,rule);
        m.used=true;
        drop62();
        return;
    }
    if (at<int16_t>(item,tr1::ITEM_ANIM)!=m.animation) {
        if (m.phase==1 && state==tr1::AS_STOP) pull(); else drop62();
        return;
    }
    const int frame=at<int16_t>(item,tr1::ITEM_FRAME)-m.first;
    if (m.phase==1) {
        if (frame==m.contact) {
            cue62("kc_brass",a.p,.3f);
            if (a.name=="sw_keeper") wild::set("k3_wheel",1);      // on its axle, before she turns it
        }
        return;
    }
    if (m.clip<0) {
        if (frame<m.contact) return;
        used62(i,rule);
        m.used=true;
        drop62();
        return;
    }
    const auto& c=kClips62[m.clip];
    const float now=float(frame)*c.frames/m.frames, out=smooth62((now-c.release)/(std::min)(6,c.frames-1-c.release)), way=way62(c,now);
    float t=f.spring?way*(1-out):on?1-way:way;
    if (a.machine) { f.turn=now>c.grab-3?(std::max)(.001f,t):0; f.slip=std::clamp((now-14)/(c.grab-20.f),0.f,1.f); }
    else {
        const std::string name(f.arm->name,strnlen(f.arm->name,16));
        if (now>=c.start) wild::restore(a.room,name.c_str(),t); else t=wild::at(name.c_str());
        if (a.name=="sw_keeper") wild::roll("k3_wheel",f.arm->angle*t);
    }
    hand62(f,a,t,smooth62((now-c.grab+7)/7)*(1-out));
    if (!m.used && now>=(m.clip==Press62?c.end:c.end-3)) { m.used=true; used62(i,rule); }
    if (m.used && now>=(std::min)(c.release+6,c.frames-1)) {
        if (cfg_testing()) log("stage: %s hand and handle at most %.1f apart",a.name.c_str(),palm::link().gap);
        if (f.spring) wild::restore(a.room,r.book.rows[f.slot].name.c_str(),0);
        m.phase=3;
        drop62();
    }
}
void stand62(uint8_t* item) {
    auto* table=*reinterpret_cast<uint8_t**>(g_base+tr1::RVA_ANIMS_PTR);
    if (table) {
        at<int16_t>(item,tr1::ITEM_ANIM)=tr1::ANIM_STOP;
        at<int16_t>(item,tr1::ITEM_FRAME)=at<int16_t>(table+tr1::ANIM_STOP*tr1::ANIM_STRIDE,tr1::ANIM_FIRST_FRAME);
        at<int16_t>(item,tr1::ITEM_STATE)=at<int16_t>(item,tr1::ITEM_GOAL)=tr1::AS_STOP;
    }
    at<int16_t>(item,tr1::ITEM_ROT_X)=0;
    at<int16_t>(item,tr1::ITEM_SPEED)=at<int16_t>(item,tr1::ITEM_FALL_SPEED)=0;
    at<uint16_t>(item,tr1::ITEM_FLAGS)&=uint16_t(~tr1::ITEM_AIRBORNE);
    auto* info=tr1::lara_info();
    at<int16_t>(info,tr1::INFO_WATER_STATUS)=0;
    at<int16_t>(info,tr1::INFO_AIR)=1800;
    at<int16_t>(info,tr1::INFO_GUN_STATUS)=0;
}
void tickStage62(uint8_t* item,kc::Room room) {
    auto& r=st::current();
    if (!r.ready) return;
    auto& m=game62;
    auto& s=line62.story;
    const int id=room>=kc::Walk?g.here:-1;
    const bool changed=id!=r.here;
    r.health=id>=0?&at<int16_t>(item,tr1::ITEM_HITPOINTS):nullptr;
    if (changed) {
        clearSignals62(id);
        m.packs=-1; m.reach=-1; m.fall=0; loose62();
#ifdef STAGE_BEASTS
        if (r.here>=0) beasts::leave();
        if (id>=0) beasts::enter(id,r.book.rooms[id].name.c_str());
#endif
    }
    r.step(id,{g.lara.x,g.lara.y,g.lara.z,g.yaw},lamp::raised());
    if (changed) {
        keys::bind(keys::Signal,keys::OnPad|keys::WithBack|
            (r.running() && cfg_int(L"menu",L"pad",1)?unsigned(keys::PadL):0u));
        m.pressed=keys::down(keys::Signal);
        if (r.running() && (r.p.guns&1)) gun62(tr1::O_PISTOLS);
        if (r.running() && (r.p.guns&2)) gun62(tr1::O_SHOTGUN);
    }
    if (id<0) { keepStage62(); return; }
    const bool air=(at<uint16_t>(item,tr1::ITEM_FLAGS)&tr1::ITEM_AIRBORNE)!=0;
    if (r.running() && m.fall>134 && !air && !swims62()) ++r.p.stats.falls;
    m.fall=air?at<int16_t>(item,tr1::ITEM_FALL_SPEED):0;
    if (m.calm && *r.health<1) { *r.health=1000; stand62(item); }
    if (*r.health<1 || at<int16_t>(item,tr1::ITEM_STATE)==8) {
        r.damage(*r.health>0?*r.health:0);
        *r.health=1;
        stand62(item);
    }
    if (r.dark) { clearSignals62(); m.reach=-1; loose62(); g.line_left=0; return; }
    if (r.running()) { signals62(); throw62(item,r); }
    else clearSignals62();
    const int packs=count62(tr1::O_MEDI)+count62(tr1::O_BIGMEDI);
    if (r.running() && m.packs>packs) { r.p.stats.packs+=unsigned(m.packs-packs); r.dirty=true; }
    m.packs=packs;
    if (m.calm) *r.health=1000;
    s.gates=r.p.gates;
    s.signalReady=(r.p.held&st::tokens)==st::tokens;
#ifdef STAGE_BEASTS
    if (room==kc::Throat && beasts::finished()) r.set(st::Inspector,true);
    if (m.inspector && !quiet_underground() && !r.flag(st::Inspector)) s.signalReady=false;
#endif
    s.parked=r.flag(st::Parked);
}
void contact62(uint8_t* item) {
    auto& r=st::current();
    if (!r.ready || r.here<0 || r.dark) return;
    handle62(item);
    line62.story.gates=r.p.gates;
    line62.story.parked=r.flag(st::Parked);
}
void syncStage62() {
    auto& r=st::current();
    if (!r.ready) return;
    auto& s=line62.story;
    if (s.saved.has(kc::Ticket)) r.give(st::Ticket,r.her);
    if (s.saved.has(kc::Loan)) r.give(st::Lamp,r.her);
    if (s.saved.has(kc::Green)) r.signal();
    if (s.saved.has(kc::Left)) r.finish();
    st::ring().held=r.p.held&~(r.flag(st::Parked)?st::bit(st::Lamp):0u);
    st::ring().korean=ko();
    keepStage62();
}
bool travelStage62(uint8_t* item,wild::P feet,wild::Step& step) {
    auto& r=st::current();
    if (!r.ready) return false;
    auto& m=game62;
    if (r.dark) {
        if (!r.recover()) {
            if (r.health && *r.health<1) *r.health=1;
            stand62(item);
            step.room=g.here;
            return true;
        }
        m.cut=r.checkpoint();
        m.dest=r.p.checkpoint;
    }
    if (m.cut<0) return false;
    const int id=m.cut;
    m.cut=-1;
    const auto* h=g.room[id].house;
    if (!h) return false;
    stand62(item);
    const auto q=outside(*h,{m.dest.x,m.dest.y,m.dest.z});
    const wild::P dest{q.x,q.y,q.z};
    const float yaw=street_yaw(*h,m.dest.yaw);
    step=wild::step(id,dest,true);
    step.room=id; step.reset=step.cut=true;
    step.move={feet,dest,yaw-at<int16_t>(item,tr1::ITEM_ROT_Y)*kPi/32768};
    line62.story.fadeIn=18;
    line62.story.failing=0;
    return true;
}
void dressStage62(Shared& frame) {
    const auto& r=st::current();
    if (!r.ready || g.here<0 || r.here!=g.here) return;
    if (r.dark) frame.dark=1;
    const auto put=[&](int model,st::Spot p,float roll=0.f,bool flat=false) {
        if (model<0) return;
        roomgl::Extra e{};
        e.room=r.here; e.model=model;
        e.p[0]=p.x; e.p[1]=p.y; e.p[2]=p.z;
        const float c=cosf(p.yaw/2),d=sinf(p.yaw/2),u=cosf(roll/2),v=sinf(roll/2);
        e.q[0]=d*v; e.q[1]=d*u; e.q[2]=c*v; e.q[3]=c*u;
        if (flat) { const float h=.70710678f; e.q[0]=c*h; e.q[1]=d*h; e.q[2]=-d*h; e.q[3]=c*h; }
        frame.extras.push_back(e);
    };
    dressSignals62(put);
    for (int i:r.book.rooms[r.here].rows) {
        const auto& a=r.book.rows[i];
        const auto& f=game62.props[i];
        if (f.gate) {
            const auto& w=*f.gate;
            const auto p=w.a+(w.b-w.a)*wild::at(a.name.c_str());
            put(f.model,{p.x,p.y,p.z,w.yaw});
        }
        if (a.kind!=st::Kind::Use) continue;
        if (a.machine && f.shut>=0 && f.open>=0 && f.handle>=0) {
            const bool shut=r.visible(i);
            const auto on=[&](float y,float z) { return st::Spot{a.p.x+z*sinf(a.p.yaw),a.p.y+y,a.p.z+z*cosf(a.p.yaw),a.p.yaw}; };
            put(shut?f.shut:f.open,a.p);
            put(f.handle,on(1.117f,.294f),-kPi*.5f*(shut?f.turn:1));
            if (shut && f.slip>0 && f.slip<1) put(f.token,on(1.314f,.36f-.13f*f.slip),0,true);     // flat, into the slot
        } else if (a.machine || r.visible(i)) put(f.model,a.p);
    }
}

// A single printed return, held for fourteen seconds. Render thread.
void table62(int width,int height,std::vector<machgl::Sprite>& list) {
    signalCount62(width,height,list);
    st::Stats stats;
    int left;
    bool kr;
    {
        const std::lock_guard<std::mutex> hold(gate);
        const auto& r=st::current();
        if (!r.table || r.here<0) return;
        stats=r.p.stats; left=r.table; kr=shared.ko;
    }
    constexpr int w=640,h=518;
    static int id=-1;
    static st::Stats last;
    static bool korean=false;
    if (id<0 || korean!=kr || std::memcmp(&stats,&last,sizeof last)) {
        last=stats; korean=kr;
        paint::Canvas c(w,h);
        const auto font=kr?L"Malgun Gothic":L"Georgia";
        const uint32_t brass=0xffd5b77a,ink=0xfff2e7c9;
        c.box(8,8,624,502,0xee112825,10);
        c.frame(17,17,606,484,brass,2,6);
        c.frame(23,23,594,472,0xff766c50,1,3);
        c.text(L"23:47",L"Georgia",46,brass,0,36,w,paint::Canvas::CENTRE,true);
        c.text(kr?L"\ub9c8\uc9c0\ub9c9 \uc5f4\ucc28":L"Last train",font,26,ink,0,96,w,paint::Canvas::CENTRE);
        c.line(72,148,568,148,brass,2);
        const wchar_t* en[]={L"Time",L"Secrets",L"Shots",L"Hits",L"Medipacks",L"Falls"};
        const wchar_t* ko_[]={L"\uc2dc\uac04",L"\ube44\ubc00",L"\ubc1c\uc0ac",L"\uba85\uc911",L"\uc0ac\uc6a9\ud55c \uad6c\uae09\uc57d",L"\ucd94\ub77d"};
        unsigned secrets=0;
        for (auto bits=stats.secrets;bits;bits&=bits-1) ++secrets;
        const unsigned n[]={stats.ticks/30,secrets,stats.shots,stats.hits,stats.packs,stats.falls};
        for (int i=0;i<6;++i) {
            const float y=170.f+50*i;
            wchar_t value[32];
            if (!i) swprintf_s(value,L"%02u:%02u:%02u",n[0]/3600,n[0]/60%60,n[0]%60);
            else swprintf_s(value,i==1?L"%u / 15":L"%u",n[i]);
            c.text(kr?ko_[i]:en[i],font,25,ink,79,y,270);
            c.text(value,L"Georgia",26,ink,361,y,198,paint::Canvas::RIGHT);
            if (i!=5) c.line(76,y+41,564,y+41,0x556c896e,1);
        }
        if (id<0) id=machgl::picture(w,h,c.rgba().data(),true);
        else machgl::repaint(id,c.rgba().data());
    }
    const float scale=(std::min)(height*.66f/h,width*.77f/w);
    const float alpha=deep::ease((std::min)(420-left,left)/18.f);
    if (id>=0) list.push_back({id,(width-w*scale)/2,(height-h*scale)/2,w*scale,h*scale,alpha});
}
