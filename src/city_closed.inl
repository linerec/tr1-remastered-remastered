// At the green door. Included under the same lock as city_deep.inl.
namespace {
namespace kc=closed;
struct ClosedLine {
    kc::Story story;
    kc::Sound sound;
    kc::Stage stage;
    kc::Store store;
    int ids[kc::Lock+1]{};
    std::vector<Use> uses;
    Use *gift=nullptr,*chain=nullptr;
    V3 bar{};
    bool loan=false, signal=false, loaded=false;
    int bend=0;
    uint32_t speaking=0;
    kc::Room cut=kc::Away;
    int ring=0;
    bool struck=false;                      // by this train already
    V3 reflection[16][15]{};
    std::vector<uint32_t> tile;
} line62;

#include "stage_game.inl"

bool signal62(const Offered& o) {
    const auto& u=g.use[g.room[g.here].plan->uses[0]+o.f.use];
    return !strncmp(u.name,"kc_signal",16);
}
kc::Room where62(int i) {
    return i<0?kc::Away:kc::room(g.room[size_t(i)].plan->name);
}
int absent62(int from,const char* missing) {
    const auto a=where62(from), b=kc::room(missing);
    if (b<kc::Halt || b>kc::Coats) return -1;
    for (int i=b;i>=kc::Halt && i<=kc::Coats;i+=a<b?1:-1)
        if (line62.ids[i]>=0) return line62.ids[i];
    return -1;
}
void say62(const char* key);
int crossing62(int from,int to,bool forward) {
    auto& s=line62.story;
    const auto a=where62(from);
    auto b=where62(to);
    // Both far passages lead back to the near end until the third walk.
    if (a==kc::Coats && (b==kc::Clerk || (b==kc::Coats && forward))) {
        forward=true;
        b=s.saved.pass==3?kc::Clerk:kc::Coats;
        to=line62.ids[b];
    }
    if (st::current().dark) return -1;
    if (s.crossing(a,b,forward)) return to;
    if (s.out.text && g.line_left<=0) {
        say62(s.out.text);
        tell(say(s.out.text),4);
    }
    s.out.text=nullptr;
    return -1;
}
void open62(size_t n) {
    closeStage62();
    line62=ClosedLine();
    auto& l=line62;
    auto& s=l.story;
    std::fill_n(l.ids,kc::Lock+1,-1);
    if (!n) return;
    // Keep the packed marks for the renderer and machinery. In the action
    // list a few otherwise unused marks also serve as moving prompts.
    l.uses.assign(g.use,g.use+n);
    g.use=l.uses.data();
    for (size_t j=0;j<g.room.size();++j) {
        if (!g.room[j].house) continue;
        const auto room=where62(int(j));
        if (room==kc::Away) continue;
        l.ids[room]=int(j);
        const auto* range=g.room[j].plan->uses;
        Use* list=l.uses.data()+range[0];
        l.stage.read(s,room,list,range[1]);
        for (unsigned k=0;k<range[1];++k) {
            auto& u=list[k];
            if (room==kc::Wait && !strncmp(u.name,"kc_line",16)) {
                u={"kc_pick",{0,0,0},-1};
                l.gift=&u;
            }
            if (room==kc::Halt && !strncmp(u.name,"kc_line",16)) u={"kc_returncar",{4.1f,1,-9.86f},1.6f};
            if (room==kc::Coats && !strncmp(u.name,"rack_00",16)) u={"kc_tags",{-22.9f,1.3f,-14.39f},1.5f};
            if (room==kc::Shed && !strncmp(u.name,"kc_chain",16)) l.chain=&u;
            if (room==kc::Bath && !strncmp(u.name,"wheel_hook",16)) l.bar={u.p[0],u.p[1],u.p[2]};
        }
    }
    if (l.ids[kc::Bath]>=0 && l.ids[kc::Shaft]<0) {
        const auto* range=g.room[size_t(l.ids[kc::Bath])].plan->uses;
        for (unsigned k=0;k<range[1];++k) {
            auto& u=l.uses[range[0]+k];
            if (!strncmp(u.name,"neck_kc_shaft",16)) { strcpy_s(u.name,"kc_park"); u.p[1]+=1; u.reach=1.65f; }
        }
    }
    wild::open(*g.file,roomgl::house,absent62);
    wild::passages(crossing62);
    openStage62(n);
    s.place();
}
void load62() {
    auto& l=line62;
    if (l.ids[kc::Walk]<0 || cfg_testing()) return;
    wchar_t root[MAX_PATH]={};
    const DWORD n=GetEnvironmentVariableW(L"LOCALAPPDATA",root,MAX_PATH);
    if (!n || n>=MAX_PATH-40) return;
    const std::wstring dir=std::wstring(root)+L"\\TRR";
    if (CreateDirectoryW(dir.c_str(),nullptr) || GetLastError()==ERROR_ALREADY_EXISTS)
        l.story.saved=l.store.open(dir+L"\\Kingsmere-closed.bin");
    const auto& p=l.story.saved;
    if (p.has(kc::Left)) lamp::left_for_her();
    if (l.story.staged) { loadStage62(dir); return; }
    const auto restore=[&](kc::Room r,unsigned done,const char* name) {
        if (p.has(done)) wild::restore(l.ids[r],name,1);
    };
    restore(kc::Halt,kc::Gate,"kc_lever");
    restore(kc::Halt,kc::Gate,"kc_gate");
    restore(kc::Shed,kc::Table,"kc_table");
    restore(kc::Shed,kc::Crane,"kc_crane");
    restore(kc::Shed,kc::Trolley,"kc_trolley");
    wild::restore(l.ids[kc::Storm],"kc_water",p.level*.5f);
    wild::restore(l.ids[kc::Storm],"kc_float",p.level*.5f);
    restore(kc::Throat,kc::Green,"kc_signal");
    restore(kc::Bath,kc::Wheel,"kc_wheel");
    restore(kc::Bath,kc::Wheel,"kc_basin");
    restore(kc::River,kc::Pump,"kc_pump");
    restore(kc::River,kc::Pump|kc::valves,"kc_water");
    restore(kc::River,kc::Pump|kc::valves,"kc_flood");
    restore(kc::Shaft,kc::Fan,"kc_fan");
}
bool offer62(const Use& u) {
    auto& l=line62;
    const auto& s=l.story;
    if (s.failing || s.breath || game62.reach>=0 || st::current().dark) return false;
    if (s.staged && !strncmp(u.name,"kc_signal",16) && (!s.signalReady || s.saved.has(kc::Green))) return false;
    if (const int i=row62(u); i>=0) {
        const auto& r=st::current();
        if (r.book.rows[i].supply==st::Signals && (!r.running() || r.p.charges>=6)) return false;
        return r.visible(i);
    }
    if (!strncmp(u.name,"kd_door",16)) return lasttrain::book.key && l.ids[kc::Walk]>=0;
    if (!strncmp(u.name,"kc_returncar",16)) return s.saved.has(kc::Car) && l.ids[kc::Home]>=0;
    if (!strncmp(u.name,"kc_drive",16)) return l.ids[kc::Halt]>=0;
    if (!strncmp(u.name,"kc_lamp",16)) return !s.saved.has(kc::Loan);
    if (!strncmp(u.name,"kc_ticket",16)) return !s.saved.has(kc::Loan);
    if (!strncmp(u.name,"kc_pick",16)) return !l.bend && s.phase==kc::Gift;
    if (!strncmp(u.name,"kc_signal",16)) return !s.saved.has(kc::Green);
    return true;
}
void say62(const char* key) {
    auto& l=line62;
    if (l.story.in.here==kc::Wait || l.story.in.here==kc::Throat) return;
    if (strncmp(key,"kc_hint_",8) && strncmp(key,"kc_help_",8) && strcmp(key,"kc_brass_key") &&
        strcmp(key,"kc_wire_up") && strcmp(key,"kc_spurs") && strcmp(key,"kc_straw") && strcmp(key,"kc_colour")) return;
    const auto it=g.words.find(key);
    if (it==g.words.end()) return;
    char words[160];
    if (WideCharToMultiByte(CP_UTF8,0,it->second.first.c_str(),-1,words,sizeof words,nullptr,nullptr))
        l.speaking=speech::say(speech::key("lara",words),nullptr,speech::Herself);
}
void apply62() {
    auto& l=line62;
    auto& s=l.story;
    const auto& p=s.saved;
    if (s.out.minutes) year::pass(s.out.minutes);
    if (s.out.cut!=kc::Away) l.cut=s.out.cut;
    if (s.out.reward) {
        lamp::left_for_her();
        if (s.staged) { lamp_kept::give(); l.loan=false; }
    }
    syncStage62();
    if (l.loan!=s.borrowed()) { l.loan=s.borrowed(); lamp::lend(l.loan); }
    if (s.out.text) {
        std::wstring ticket;
        if (!strcmp(s.out.text,"kc_single")) {
            const auto date=almanac::date(int(p.date));
            wchar_t when[40];
            swprintf_s(when,L"%02d.%02d.1997",date.day,date.month);
            ticket=when;
            if (p.holes) ticket+=L"  "+std::wstring((std::min)(p.holes,12u),L'\u25cb');
        }
        say62(s.out.text);
        const auto line=say(s.out.text,ticket);
        tell(line,long_enough(line));
    }
    if (g.here>=0) l.sound.cues(s.out);
    s.out={};
    auto closedProgress=p;
    closedProgress.flags|=game62.legacy;
    l.store.update(closedProgress);
}
bool use62(const Use& u) {
    if (const int i=row62(u); i>=0) { if (offer62(u)) begin62(i); return true; }
    if (strncmp(u.name,"kc_",3) && strncmp(u.name,"kd_door",16)) return false;
    if (offer62(u)) {
        if (!strncmp(u.name,"kc_pick",16)) { line62.bend=60; return true; }
        if (!strncmp(u.name,"kd_door",16)) line62.story.saved.flags|=kc::Roster|kc::Key;
        line62.story.use(u.name,{u.p[0],u.p[1],u.p[2]});
        apply62();
    }
    return true;
}
void works62() {
    auto& l=line62;
    auto& s=l.story;
    const auto& p=s.saved;
    if (s.staged && s.in.here!=kc::Throat) {
        if (s.in.here==kc::Shed && l.chain) {
            wild::P tip;
            if (wild::tip("kc_chain",tip)) { l.chain->p[0]=tip.x; l.chain->p[1]=tip.y; l.chain->p[2]=tip.z; }
        }
        return;
    }
    const auto& h=*g.room[size_t(g.here)].house;
    switch (s.in.here) {
    case kc::Halt:
        if (p.has(kc::Gate)) { wild::set("kc_lever",1); wild::set("kc_gate",1); }
        break;
    case kc::Shed: {
        if (p.has(kc::Table)) wild::push("kc_table");
        if (p.has(kc::Crane)) wild::set("kc_crane",1);
        if (p.has(kc::Trolley)) wild::set("kc_trolley",1);
        wild::P tip;
        if (l.chain && wild::tip("kc_chain",tip)) {
            l.chain->p[0]=tip.x; l.chain->p[1]=tip.y; l.chain->p[2]=tip.z;
        }
        break;
    }
    case kc::Storm:
        wild::set("kc_float",p.level*.5f);
        wild::set("kc_water",p.level*.5f);
        break;
    case kc::Throat:
        if (p.has(kc::Green)) wild::set("kc_signal",1);
        break;
    case kc::Bath:
        if (!p.has(kc::Wheel)) {
            const auto a=outside(h,l.bar);
            hook::fitting(hook::Lever,2347,kX0+a.x,kY0-a.y,kZ0+a.z);
            if (hook::pulled(hook::Lever,2347) ||
                (climb::busy() && hypotf(g.lara.x-l.bar.x,g.lara.z-l.bar.z)<.68f && fabsf(g.lara.y+2-l.bar.y)<.51f))
                s.use("kc_wheel",{l.bar.x,l.bar.y,l.bar.z});
        }
        if (p.has(kc::Wheel)) { wild::set("kc_wheel",1); wild::set("kc_basin",1); }
        break;
    case kc::River:
        if (p.has(kc::Pump)) wild::set("kc_pump",1);
        if (p.has(kc::Pump|kc::valves)) { wild::set("kc_water",1); wild::set("kc_flood",1); }
        break;
    case kc::Shaft: wild::revolve("kc_fan",p.has(kc::Fan)); break;
    default: break;
    }
}
// The same unarmed pickup Lara uses at the case. The blackout starts at
// the bottom of the reach, leaving the engine to finish the animation.
void reach62(uint8_t* item) {
    auto& l=line62;
    auto& s=l.story;
    if (!l.bend || s.phase!=kc::Gift) return;
    if (l.bend<0) {
        if (!++l.bend) s.use("kc_pick",s.lamp);
        return;
    }
    if (!--l.bend || hypotf(s.in.her.x-s.lamp.x,s.in.her.z-s.lamp.z)>1.65f) { l.bend=0; return; }
    if (at<int16_t>(item,tr1::ITEM_STATE)!=tr1::AS_STOP || (at<uint16_t>(item,tr1::ITEM_FLAGS)&tr1::ITEM_AIRBORNE)) return;
    auto* table=*reinterpret_cast<uint8_t**>(g_base+tr1::RVA_ANIMS_PTR);
    for (int k=0;table && k<160;++k) {
        auto* a=table+k*tr1::ANIM_STRIDE;
        if (at<int16_t>(a,tr1::ANIM_STATE)!=39) continue;
        const int next=at<int16_t>(a,tr1::ANIM_NEXT_ANIM);                        // the one that ends on her feet, not the swimmer's
        if (next<0 || next>=200 || at<int16_t>(table+next*tr1::ANIM_STRIDE,tr1::ANIM_STATE)!=tr1::AS_STOP) continue;
        const int16_t start=at<int16_t>(a,tr1::ANIM_FIRST_FRAME);
        const int frames=at<int16_t>(a,tr1::ANIM_FRAME_END)-start;
        if (frames<10 || frames>126) continue;
        at<int16_t>(item,tr1::ITEM_ANIM)=int16_t(k);
        at<int16_t>(item,tr1::ITEM_FRAME)=start;
        at<int16_t>(item,tr1::ITEM_GOAL)=tr1::AS_STOP;
        at<int16_t>(item,tr1::ITEM_STATE)=39;
        l.bend=-frames/2;
        return;
    }
    l.bend=-12;
}
void step62(uint8_t* item) {
    auto& l=line62;
    auto& s=l.story;
    const auto r=where62(g.here);
    if (!l.loaded) { load62(); l.loaded=true; }
    tickStage62(item,r);
    if (r==kc::Away && s.in.here==kc::Away) { if (l.store.dirty) apply62(); return; }
    kc::Input in{r,{g.lara.x,g.lara.y,g.lara.z},g.yaw,g.scene.hour,year::today(),quiet_underground(),lamp::raised()};
    in.covers=[](kc::Point p) {
        const auto q=outside(*g.room[size_t(g.here)].house,{p.x,p.y,p.z});
        return lamp::covers(q.x+kX0,kY0-q.y,q.z+kZ0);
    };
    if ((r==kc::Wait || r==kc::Throat) && l.speaking) {
        speech::stop(l.speaking,60);
        l.speaking=0;
    }
    if (st::current().dark) { s.in=in; return; }
    if (r==kc::High) s.stuck=0;       // the key is no longer tucked into the roster
    s.step(in);
    contact62(item);
    if (r==kc::Wait) reach62(item);
    // Whoever is not in a recess when the train goes by is struck, once.
    if (float x; r==kc::Walk && kc::passing(s.local,in.hour,x)) {
        if (!l.struck && stage::open() && g.lara.z<-10.05f && g.lara.z>-14.4f && g.lara.y<3.3f && fabsf(g.lara.x-x)<31.4f) {
            const auto p=outside(*g.room[size_t(g.here)].house,{g.lara.x,g.lara.y+1,g.lara.z});
            fight::shock(outcry::Rail,p.x,p.z); // CRY
            stage::hurt(120,"train",p.x,p.y,p.z);
            l.struck=true;
        }
    } else l.struck=false;
    if (r==kc::Away) { l.stage.number=0; l.stage.previous=r; l.sound={}; apply62(); return; }
    if (r>=kc::Walk) {
        works62();
        g.room[size_t(g.here)].lamps=(s.in.quiet || (s.lit() && st::current().lamps()))?1.f:0.f;
        if (s.failing) g.line_left=0;
        if (l.gift) {
            const auto a=s.lamp;
            *l.gift={"kc_pick",{a.x,a.y+.21f,a.z},s.phase==kc::Gift?1.48f:-1.f};
        }
    }
    l.stage.step(s,*g.room[size_t(g.here)].house);
    if (r==kc::Coats && s.saved.pass==3 && !s.saved.has(kc::Left) && !in.quiet && g.lara.x>16) {
        auto joint=reinterpret_cast<void(__fastcall*)(uint8_t*,int32_t*,int)>(g_base+tr1::RVA_JOINT_ABS_POS);
        auto& pose=l.reflection[(l.ring++)%16];
        for (int j=0;j<15;++j) {
            int32_t a[3]={};
            joint(item,a,j);
            pose[j]=inside(*g.room[size_t(g.here)].house,a[0]-kX0,kY0-a[1],a[2]-kZ0);
        }
    } else l.ring=0;
    apply62();
}
// A dark reflection broken at the grout lines. Project the fifteen joints of
// the pose half a second ago through the plane of the end wall.
void reflection62(Shared& frame) {
    auto& l=line62;
    if (l.ring<16 || g.here<0 || g.lara.x<20) return;
    const auto& joints=l.reflection[l.ring%16];
    const auto* eye=reinterpret_cast<int32_t*>(g_base+tr1::RVA_CAMERA_POS_X);
    const V3 lens=inside(*g.room[size_t(g.here)].house,eye[0]-kX0,kY0-eye[1],eye[2]-kZ0);
    constexpr int w=192,h=128;
    constexpr float wall=29.978f;
    l.tile.assign(w*h,0);
    const int parent[]={7,0,1,2,0,4,5,14,7,8,9,7,11,12,14};
    const float radius[]={.17f,.098f,.072f,.058f,.098f,.072f,.058f,.15f,.064f,.049f,.046f,.064f,.049f,.046f,.126f};
    for (int i=0;i<15;++i) {
        const auto& a=joints[i]; const auto& b=joints[parent[i]];
        for (int k=0;k<=14;++k) {
            const float t=k/14.f, depth=wall-a.x-(b.x-a.x)*t;
            const float f=(wall-lens.x)/(std::max)(.1f,wall-lens.x+depth);
            const int x=int(w*.5f+48*(12.5f+lens.z+f*(a.z+(b.z-a.z)*t-lens.z)));
            const int y=int(h-48*(lens.y+f*(a.y+(b.y-a.y)*t-lens.y)));
            const int r=int(radius[i]*48*f+.8f);
            for (int v=(std::max)(0,y-r);v<=(std::min)(h-1,y+r);++v)
                for (int u=(std::max)(0,x-r);u<=(std::min)(w-1,x+r);++u)
                    if ((v-y)*(v-y)+(u-x)*(u-x)<=r*r && u%11 && v%7)
                        l.tile[size_t(v*w+u)]=i==7 || i==0?0x804c5141u:0x80293135u;
        }
    }
    const int pic=play::canvas("kc_glaze",w,h,l.tile,uint64_t(g.steps));
    if (pic<0) return;
    roomgl::Screen c{};
    c.room=g.here; c.picture=pic; c.mask=true;
    c.o[0]=wall; c.o[2]=-14.5f;
    c.u[2]=4; c.v[1]=h/48.f;
    frame.screens.push_back(c);
}
void dress62(Shared& frame) {
    auto& l=line62;
    auto& s=l.story;
    if (g.here<0 || s.in.here==kc::Away || (s.in.here==kc::High && l.ids[kc::Walk]<0)) return;
    if (s.in.here>=kc::Walk) {
        frame.state[size_t(g.here)].lamps=(s.in.quiet || (s.lit() && st::current().lamps()))?1.f:0.f;
        frame.dark=(std::max)(frame.dark,s.fade());
    }
    dressStage62(frame);
    l.stage.dress(s,g.here,frame.extras);
    reflection62(frame);
}
void people62(std::vector<Person>& out) {
    const auto& st=line62.stage;
    for (int i=0;i<st.number && out.size()<kPeople;++i) out.push_back(st.people[i]);
}
int bodies62(float x,float y,float z,float reach,crowd::Body* out,int room) {
    const auto& l=line62;
    if (l.story.in.here!=kc::Wait || l.story.phase>=kc::Guard) return 0;
    int n=0;
    for (int i=0;i<l.stage.number && n<room;++i) {
        const auto& a=l.stage.people[i].now;
        if (fabsf(a.p[1]-y)>M || hypotf(a.p[0]-x,a.p[2]-z)>reach || l.story.folk[i].p.z<-15.72f) continue;
        crowd::Body b{};
        b.x=a.p[0]; b.y=a.p[1]; b.z=a.p[2]; b.yaw=a.yaw; b.who=0x20000+i;
        b.trait|=crowd::Firm;
        out[n++]=b;
    }
    return n;
}
void sound62(citymix::Scene& mix,const citymix::Bank& bank,const float ear[3],const float* look,float foot) {
    const auto& s=line62.story;
    const auto& h=*g.room[size_t(g.here)].house;
    const auto p=inside(h,ear[0],ear[1],ear[2]);
    kc::Listener a;
    a.ear={p.x,p.y,p.z};
    a.yaw=look?room_yaw(h,atan2f(look[0],look[1])):s.in.yaw;
    a.foot=foot;
    if (s.in.here==kc::Storm || s.in.here==kc::River) a.water=wild::level("kc_water");
    if (s.in.here==kc::Bath) { a.water=wild::level("kc_basin"); a.pool=wild::level("kc_pool"); }
    if (s.in.here==kc::Shaft) a.fan=wild::at("kc_fan");
    if (s.in.here==kc::Shed && line62.chain) {
        a.crane=wild::at("kc_crane");
        a.trolley=wild::at("kc_trolley");
        const float* tip=line62.chain->p;
        a.chain={tip[0],tip[1],tip[2]};
    }
    if (s.in.here>=kc::Walk) {
        const auto& run=st::current();
        a.lamps=!run.ready || run.lamps();
        a.live=run.ready && run.is("power");
        a.record=run.ready && !run.is("record_off");
        a.submerged=wild::diving();
        a.air=wild::breath();
        const auto grip=climb::now().kind;
        a.attached=hook::busy() || grip==climb::Line || grip==climb::Rope;
        if (const auto* item=tr1::lara_item()) {
            const int state=*reinterpret_cast<const int16_t*>(item+tr1::ITEM_STATE);
            a.climbing=grip==climb::Ladder || (state>=59 && state<=64);
        }
        const auto& her=s.in.her;
        const V3 at_=outside(h,{her.x,her.y,her.z});
        wild::Water water;
        if (wild::water({at_.x,at_.y,at_.z},water) && at_.y<water.surface) {
            a.wet=true;
            a.flow=hypotf(water.drift.x,water.drift.z)*30/M;
        }
        switch (s.in.here) {
        case kc::Pits: a.water=wild::level("kp_main"); break;
        case kc::Drain: a.water=wild::level("k3_tide"); break;
        case kc::Lock: a.water=wild::level("k5_tank1"); break;
        case kc::River:
            if (s.staged) a.water=wild::level(her.x<-6?"k5_reach1":her.x<6?"k5_reach2":"k5_reach3");
            break;
        case kc::Shed: a.table=wild::at("kc_table"); break;
        default: break;
        }
        // One positional hiss, from the closest burning tin.
        float closest=1.e6f;
        for (const auto& t:charge::rack().tins) if (t.room==g.here && t.red()) {
            const float d=hypotf(t.p.x-her.x,t.p.z-her.z);
            if (d>=closest) continue;
            closest=d;
            a.flare={t.p.x,t.p.y,t.p.z};
            a.hiss=.17f*(std::min)(1.f,(charge::burn+charge::fuse-t.age)/12.f);
        }
        // Two seconds' approach to a marked ambush at walking pace.
        if (run.running()) for (int j:run.book.rooms[run.here].rules) {
            const auto& rule=run.book.rules[j];
            if (rule.on!=st::Near && rule.on!=st::Take && rule.on!=st::Use) continue;
            if (rule.on==st::Near && run.slots[run.rules+j].value) continue;
            for (const auto& act:rule.actions) if (act.verb==st::Beast && !a.threat) {
                int id=rule.id;
                if (rule.on==st::Take) {
                    id=-1;
                    for (int k:run.book.rooms[run.here].rows)
                        if (run.book.rows[k].key==rule.id && run.visible(k)) { id=k; break; }
                }
                if (id<0 || (rule.on==st::Use && run.choice(id)!=&rule)) continue;
                const auto& m=run.book.rows[id].p;
                if (hypotf(her.x-m.x,her.z-m.z)<rule.radius+3.6f && fabsf(her.y-m.y)<rule.radius+2)
                    a.threat=true;
            }
        }
#ifdef STAGE_BEASTS
        if (!s.in.quiet && run.running()) {
            beasts::Body b[96];
            const int n=beasts::bodies(b,96);
            float nearRat=1.e6f;
            a.round=beasts::rounds();
            for (int j=0;j<n;++j) {
                const auto& q=b[j];
                const kc::Point pos{q.p[0],q.p[1],q.p[2]};
                const float d=hypotf(pos.x-her.x,pos.z-her.z);
                if (q.kind==beasts::Rat && d<21) {
                    ++a.rats;
                    if (d<nearRat) { a.pack=pos; nearRat=d; }
                }
                if (q.kind==beasts::Inspector) { a.man=true; a.inspector=pos; }
                if (d<6) a.threat=true;
            }
        }
#endif
    }
    line62.sound.step(s,a,mix,bank);
}

// The hall stair joins the museum if its door is open. A player who has
// never been to the bell tower must still be able to walk out via the library.
bool gallery62(uint8_t* item,wild::P& target) {
    uint8_t* all=tr1::rooms();
    auto* items=*reinterpret_cast<uint8_t**>(g_base+tr1::RVA_ITEMS_PTR);
    const int n=*reinterpret_cast<int16_t*>(g_base+tr1::RVA_ROOM_COUNT);
    if (!all || !items || n<=7) return false;
    int to=-1;
    for (int i=0;i<n;++i) {
        auto* room=all+size_t(i)*tr1::ROOM_SIZE;
        if (at<int32_t>(room,tr1::ROOM_X)==34*1024 && at<int32_t>(room,tr1::ROOM_Z)==36*1024 &&
            at<int16_t>(room,tr1::ROOM_NX)==11 && at<int16_t>(room,tr1::ROOM_NZ)==12) { to=i; break; }
    }
    if (to<0) return false;
    uint8_t* lib=all+7*tr1::ROOM_SIZE;
    const int nz=at<int16_t>(lib,tr1::ROOM_NZ);
    const int x=43-(at<int32_t>(lib,tr1::ROOM_X)>>10),z=47-(at<int32_t>(lib,tr1::ROOM_Z)>>10);
    uint8_t* grid=at<uint8_t*>(lib,tr1::ROOM_SECTORS);
    if (!grid || x<0 || x>=at<int16_t>(lib,tr1::ROOM_NX) || z<0 || z>=nz) return false;
    if (at<int8_t>(grid+(x*nz+z)*tr1::SECTOR_STRIDE,tr1::SECTOR_FLOOR)==tr1::SECTOR_WALL) to=7;
    target={43.39f*1024-kX0,kY0+1280,(to==7?48.25f:45.32f)*1024-kZ0};
    auto move=reinterpret_cast<void(__fastcall*)(int16_t,int16_t)>(g_base+tr1::RVA_ITEM_NEW_ROOM);
    move(int16_t((item-items)/tr1::ITEM_STRIDE),int16_t(to));
    *reinterpret_cast<int16_t*>(g_base+tr1::RVA_CAMERA_ROOM)=int16_t(to);
    *reinterpret_cast<int16_t*>(g_base+tr1::RVA_CAMERA_TARGET_X+12)=int16_t(to);
    return true;
}
bool park62(wild::P& dest) {
    // Queen's Park. Pick clear turf near the centre rather than a tree or water.
    for (int i=0;i<81;++i) {
        const float x=1024.f*(309.5f+i%9), z=1024.f*(392.5f+i/9);
        Ground a{};
        if (!ground(x+kX0,-30000,z+kZ0,a) || a.water || a.built) continue;
        cityphys::Walk w;
        w.who=-1;
        w.from[0]=w.to[0]=x; w.from[1]=w.to[1]=a.height; w.from[2]=w.to[2]=z;
        const auto check=cityphys::slide(w);
        if (check.stuck || check.over<a.height+w.height || check.on>a.height+60) continue;
        dest={check.pos[0],a.height,check.pos[2]};
        return true;
    }
    return false;
}
bool travel62(uint8_t* item,wild::P feet,wild::Step& step) {
    auto& l=line62;
    if (travelStage62(item,feet,step)) return true;
    const auto next=l.cut;
    if (next==kc::Away) return false;
    l.cut=kc::Away;
    int id=-1;
    wild::P dest{};
    float yaw=0;
    if (next==kc::Park || next==kc::Museum) {
        if (!(next==kc::Park?park62(dest):gallery62(item,dest))) {
            tell(say("kc_no_exit"),4);
            return false;
        }
    } else {
        id=l.ids[next];
        if (id<0) return false;
        const House& h=*g.room[size_t(id)].house;
        V3 p{};
        switch (next) {
        case kc::Walk: p={-31.06f,0,-8.84f}; yaw=kPi/2; break;
        case kc::High: p={29,0,-5.79f}; yaw=kPi; break;
        case kc::Coats: p={-26,0,-12.52f}; yaw=kPi/2; break;
        case kc::Halt: p={4.1f,0,-10.65f}; yaw=kPi; break;
        case kc::Home: p={1,.06f,-12.17f}; yaw=kPi; break;
        default: return false;
        }
        yaw=street_yaw(h,yaw);
        const auto q=outside(h,p);
        dest={q.x,q.y,q.z};
    }
    // Enter the new collision frame now, also when leaving the set altogether.
    step=wild::step(id,dest,true);
    step.room=id; step.reset=step.cut=true;
    step.move={feet,dest,yaw-at<int16_t>(item,tr1::ITEM_ROT_Y)*kPi/32768};
    l.story.fadeIn=24;
    if (next==kc::Coats) tell(say("kc_hole",std::to_wstring(l.story.saved.holes)),4);
    return true;
}
}
