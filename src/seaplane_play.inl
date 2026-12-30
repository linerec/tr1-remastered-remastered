// Included in boat.cpp. The helm owns the item throughout the leap and the hang.
// A miss returns it to ordinary water control, with the ladder coming back to it.
namespace trmod::seaplane {
namespace {
using boat::hull;
using boat::sea;
using boat::driver;
using boat::field;
using boat::unit;
using boat::clamp;
using boat::aboard;
Run run;
bool live=false,silent=false,letGo=false,key=false;
Hull saved;
void publish() {
    std::lock_guard<std::mutex> guard(frameLock);
    visible=live;
    aboardPlane=live && run.carries();
    if(live) frame=run;
}
void reset() {
    if(!live) return;
    if(borrowed) hull=saved;
    run=Run{};
    live=borrowed=silent=letGo=key=false;
    publish();
}
void soundAt(const char* name,Point p,const char* fallback) {
    float pos[]={p.x*unit,p.y*unit-2560,p.z*unit};
    if(!citysound::play(name,pos)) citysound::play(fallback,pos,.79f);
}
void board(uint8_t* it,float x,float z,float yaw,float speed) {
    boat::cancel(); boat::driveFor=0;
    boat::place(hull,sea,x,z,yaw);
    hull.speed=speed;
    boat::rider=it; driver=true; boat::cool=0;
    boat::sit(it);
    std::lock_guard<std::mutex> guard(boat::pictures);
    boat::trail.count=0;
}
void pose(uint8_t* it) {
    const auto& p=run.plane;
    const float k=run.side;
    moves::Want w;
    Point hips;
    if(run.hold==Hanging) {
        auto at=[&](float x,float y,float z){return aboard(p,k*x,y,run.along+z);};
        run.feet=at(grip+.13f,top,0);
        hips=at(grip+.15f,rail-1.09f,-.055f);
        w.move=moves::ToyBar; w.grip=moves::Rung; w.held=15;
        w.phase=.50f;
        w.yaw=p.yaw-k*1.57079633f;
        w.pitch=k*p.roll; w.roll=-k*p.pitch;
        for(int j=0;j<2;++j) {
            float a=k*(2*j-1);
            boat::level(at(grip,rail,a*.23f),w.hand[j]);
            boat::level(at(track+.485f,top+.016f,a*.105f),w.foot[j]);
        }
    } else {
        bool vault=run.hold==Vault;
        float u=clamp(run.move/(vault?14.f:19.f));
        w.move=vault?moves::HurdleLow:moves::ToyRelease;
        w.phase=u;
        w.yaw=vault?hull.yaw-k*1.57079633f*u:p.yaw-k*1.57079633f;
        hips=run.feet; hips.y+=vault?.49f+.34f*u:.84f;
        if(vault && u>.2f && u<.78f) {
            int hand=k>0?1:0;
            w.held=uint8_t(1<<hand); w.grip=moves::Rung;
            boat::level(aboard(hull,.32f,1.295f,1.36f),w.hand[hand]);
        }
    }
    boat::move(it,run.feet,false);
    field<int16_t>(it,tr1::ITEM_ROT_Y)=int16_t(int(w.yaw*10430.378f));
    boat::level(hips,w.body);
    moves::want(w);
}
void finish(uint8_t* it) {
    if(borrowed) {
        boat::stop();
        rig::guest.fetch_and(~unsigned(rig::Ninth));
        reset();
        boat::move(it,aboard(hull,0,.28f,-4.45f),true);
    } else {
        rig::happened(rig::Float);
        if(rig::leave) rig::leave();
        // A cancelled or unavailable departure must never strand her above the town.
        boat::sit(it);
        reset();
    }
}
bool tick(uint8_t* it,float gas,float wheel) {
    if(!offered() || (live && borrowed && !rig::visiting(rig::Ninth))) {
        if(live && run.carries() && driver) boat::sit(it);
        reset(); return false;
    }
    if(!live) {
        live=true; borrowed=rig::visiting(rig::Ninth);
        run.wind=3*clamp(weather::wind());
        if(borrowed) { saved=hull; board(it,pier-9,gap+15,2.01f,0); }
    }
    auto& p=run.plane;
    if(driver && run.hold==Swimming) run.hold=Helm;
    if(!driver && run.carries()) { reset(); return false; }
    if(letGo && run.hold==Hanging && (run.phase==Climb ||
       hypotf(hull.x-run.feet.x,hull.z-run.feet.z)>36)) {
        if(borrowed) { finish(it); return true; }
        boat::sit(it);
        reset(); return true;
    }
    if(!driver) gas=wheel=0;
    if(driver && run.phase!=Load && !run.carries() && hypotf(hull.x-p.x,hull.z-p.z)>470)
        run=Run{};
    if(run.phase==Load && !run.watching && hypotf(hull.x-p.x,hull.z-p.z)>90) {
        silent=false;
        publish(); return false;
    }
    auto before=run.phase;
    int old=run.boxes;
    run.rate=float(year::rate());
    run.advance(hull,driver,gas,run.phase==Climb?0:sea.at(p.x,p.z).height);
    if(run.boxes!=old) soundAt("float_box",{pier,1.6f,gap-launchSide},"hit_wood");
    if(run.phase==Break && before!=Break) {
        if(!borrowed) rig::late.fetch_add(1);
        soundAt("float_horn",run.smack,"lock_horn");
    }
    if(!driver && run.hold==Swimming) {
        auto q=&field<int32_t>(it,tr1::ITEM_POS_X);
        Point swimmer={q[0]/unit+boat::ox,0,q[2]/unit-boat::oz};
        if(hypotf(swimmer.x-hull.x,swimmer.z-hull.z)<55) run.recover(hull,swimmer);
        else run.hold=Helm;
    }
    run.controls(hull,gas,wheel);
    Channel water(run,sea);
    boat::step(hull,water,gas,wheel);
    if(driver) {
        bool down=key || (!menu_is_open() && !input_gate_active() && !quest_scene_on() &&
            (raw_input_flags()&tr1::IN_JUMP)!=0);
        key=false;
        if(down && !run.pressed && run.nearStep(hull) && run.hold==Helm &&
           !borrowed && rig::may_leave && !rig::may_leave()) run.pressed=true;
        Hold last=run.hold;
        run.jump(hull,down);
        if(letGo && run.carries()) {
            if(run.hold==Vault) run.feet=aboard(hull,run.side*1.74f,0,1.42f);
            if(run.hold==Hanging) run.feet=aboard(p,run.side*(track+1.17f),0,run.along);
            run.release();
        }
        letGo=false;
        if(run.hold==Swimming) {
            // Return the last part of the fall to the ordinary swimming controller.
            run.feet.y=.22f;
            boat::move(it,run.feet,true);
            soundAt("hit_water",run.feet,"boat_slap");
            boat::stop();
        } else if(run.phase==Away) { finish(it); return true; }
        else if(run.carries()) {
            pose(it);
            if(run.hold==Hanging && last!=Hanging) soundAt("float_clasp",run.feet,"boat_hit");
        } else boat::sit(it);
    }
    bool off=run.carries() || run.quiet(hull);
    if(off && !silent) sound::engine(EngineSound{},0,0,0);
    silent=off;
    publish();
    return true;
}
const wchar_t* offer(bool act,bool ko) {
    if(!live || !driver) return nullptr;
    if(run.carries()) {
        if(act) letGo=true;
        if(run.hold==Hanging && (run.phase==Climb || hypotf(hull.x-run.feet.x,hull.z-run.feet.z)>36))
            return ko?L"\ubcf4\ud2b8\ub85c \ub3cc\uc544\uac00\uae30":L"Return to boat";
        return ko?L"\ub193\uae30":L"Let go";
    }
    if(!act && run.nearStep(hull))
        return ko?L"\uc810\ud504  \ud50c\ub85c\ud2b8\ub85c":L"Jump to the float";
    return nullptr;
}
int test(const char* command,uint8_t* it) {
    const char* name=command+5;
    while(*name==' ') ++name;
    if(!strcmp(name,"state")) {
        log("seaplane: on %d phase %d hold %d %.2f %.2f %.2f m/s %.2f m height %.2f load %d seen %d",
            live,int(run.phase),int(run.hold),run.plane.x/block,run.plane.z/block,
            run.plane.speed,run.plane.y,run.loading,run.boxes,run.seen);
        return 0;
    }
    if(!strcmp(name,"jump")) { key=true; return 0; }
    if(!strcmp(name,"drop")) { letGo=true; return 0; }
    if(!strcmp(name,"off")) {
        rig::guest.fetch_and(~unsigned(rig::Ninth));
        if(driver && borrowed) boat::stop();
        reset(); return 0;
    }
    const char* states[]={"load","engines","taxi","turn","slow","hump","step","climb","break","round","return","align","away"};
    int n=0;
    while(n<=Away && strcmp(name,states[n])) ++n;
    bool miss=!strcmp(name,"miss"),hang=!strcmp(name,"hang");
    bool vault=!strcmp(name,"vault"),leap=!strcmp(name,"leap");
    if(miss || hang || vault || leap) n=Step;
    if(n>Away) { log("seaplane: unknown test word %s",name); return 0; }
    if(!offered()) rig::call(rig::Ninth);
    if(!live) { saved=hull; live=true; borrowed=rig::visiting(rig::Ninth); }
    run=Run{};
    auto& p=run.plane;
    for(int i=0;i<3600 && int(run.phase)!=n;++i) {
        run.watching=true;
        if((n==Climb || n==Away) && run.phase==Step) run.hold=Hanging;
        run.advance(hull,false,0,0);
    }
    if(n==Step) for(int i=0;i<96;++i) run.advance(hull,false,0,0);
    auto at=aboard(p,miss?9.f:-5.f,0,-2.65f);
    if(n==Load || n==Engines) board(it,pier-9,gap+15,2.01f,0);
    else if(n==Climb || n==Away) board(it,lane-5,start+168,0,0);
    else board(it,at.x,at.z,p.yaw,p.speed);
    if(hang || n==Climb || n==Away) {
        run.hold=Hanging; run.side=-1; run.along=1.15f;
        pose(it);
    }
    if(n==Step && !hang) { boat::gas=1; boat::wheel=0; boat::driveFor=300; }
    key=miss || vault || leap; letGo=false;
    publish(); boat::publish();
    return vault?8:leap?23:0;
}
}
void mix(citymix::Scene& scene,const citymix::Bank& bank,const float* ear,const float* look) {
    if(!live) return;
    auto loop=[&](const char* name,const char* other,Point p,unsigned id,float volume,float pitch) {
        float x=p.x-ear[0]/unit,z=p.z-ear[2]/unit,d=hypotf(x,z);
        float gain=volume*clamp(1-d/470)/(1+.014f*d);
        if(gain<.001f || scene.count>=citymix::kPlays) return;
        int n=bank.find(name);
        if(n<0) n=bank.find(other);
        if(n<0 || !bank.groups()[n].count) return;
        auto& group=bank.groups()[n];
        auto& voice=scene.play[scene.count++];
        voice={}; voice.key=0x46500000u+id; voice.clip=uint16_t(group.first);
        voice.flags=citymix::Loop; voice.gain=group.level*gain;
        voice.pitch=pitch; voice.send=.11f;
        voice.side=(x*look[1]-z*look[0])/fmaxf(1,d);
        voice.ahead=(z*look[1]+x*look[0])/fmaxf(1,d);
        voice.cut=18000/(1+d/90);
    };
    for(int i=0;i<2;++i) {
        auto at=aboard(run.plane,i?3.4f:-3.4f,4,2);
        loop(i?"float_star":"float_port","strip_roar",at,i,.68f*run.power[i],.56f+.47f*run.power[i]+.014f*i);
    }
    loop("float_spume","boat_wash",aboard(run.plane,0,0,-2),2,run.spray,.82f+.018f*run.plane.speed);
}
}
