// In quest.cpp. Local reactions yield to scripted movement, active combat,
// the dialogue companion and major street incidents.
namespace social {
using namespace encounter;
struct Street {
    street::Pose last{},now{};
    bool valid=false,previous=false;
    int line=0,silence=0,speaker=-1,clock=0,nextPair=0;
} scene;
void reset(){scene={};}
// Entered under life::Channel's lock, even when nobody has opened a talk.
void incident(){
    dialogue::Scene cast;
    if(!will::scene(cast))return;
    if(!_wcsicmp(g_lang,L"ko"))cast.flags|=dialogue::Korean;
    dialogue::Answered answer{};
    if(dialogue::exchange_scene(cast,answer))will::answered(answer);
}
daily::Identity identity(int i,const Npc& d) {
    static const std::map<std::string,daily::Identity> cast{
#include "../build/resident_traits.inc"
    };
    auto role=cast.find(d.id);
    auto who=role!=cast.end()?role->second:daily::Identity{crowd::profile(i),daily::Transport};
    if(const auto* p=life::plan(i))who.traits={int(p->courage),int(p->aggression),int(p->warmth)};
    return who;
}
Profile traits(int i,const Npc& d) {
    return identity(i,d).traits;
}
void say(size_t k,Act a,Profile who) {
    if((life::live.owner && a!=Accepted && a!=Rejected) || scene.silence || g_scene.on || g_run.on || g_ui.bicycle ||
       g_ui.box || bike_riding() || g_ui.ambient[0])return;
    const auto& d=g_script.npcs[k];
    const int i=g_npc[k].item;
    const bool ko=!_wcsicmp(g_lang,L"ko");
    const wchar_t* line=nullptr;
    switch(a){
    case Uneasy:
        if(who.warmth>=68){
            line=ko?L"\uc2e4\ub840\uc9c0\ub9cc \ud55c \ubc1c\ub9cc \ubb3c\ub7ec\ub098 \uc8fc\uc2e4\ub798\uc694?":L"Would you mind taking a step back?";
            break;
        }
        line=ko?L"\uae38\uc740 \ub113\uc740\ub370 \uaf2d \uc5ec\uae30 \uc11c\uc154\uc57c\uaca0\uc5b4\uc694?":L"Plenty of pavement, isn't there?";break;
    case Jostle:
        if(d.id=="constable")line=ko?L"\uad1c\ucc2e\uc73c\uc2ed\ub2c8\uae4c? \uc800\ub3c4 \ubabb \ubd24\uc2b5\ub2c8\ub2e4.":L"All right there? Didn't see you myself.";
        else if(who.warmth>=65)line=ko?L"\uc5b4\uba38, \ubbf8\uc548\ud574\uc694. \ubabb \ubd24\ub124\uc694.":L"Oh, sorry. Didn't see you there.";
        else if(who.aggression>=70)line=ko?L"\uc55e \uc880 \ubcf4\uace0 \ub2e4\ub140\uc694!":L"Watch it!";
        else line=ko?L"\uc778\uc0ac \ud55c\ubc88 \ubb35\uc9c1\ud558\uc2dc\ub124\uc694.":L"Well, that's one way to say hello.";
        break;
    case Remember:
        line=ko?L"\uc544\uae4c \uadf8\ubd84\uc774\uad70\uc694. \uc774\ubc88\uc5d4 \uc0b4\uc0b4 \ubd80\ud0c1\ud574\uc694.":L"You again. Gently this time.";break;
    case Warn:
        if(bodies[i].personal.friction<=1){
            line=ko?L"\uc880 \ub5a8\uc5b4\uc838\uc694.":L"Give us a bit of room.";
            break;
        }
        line=ko?L"\uc544\uae4c \ud55c \ubc88\uc774\uba74 \ub410\uc796\uc544\uc694.":L"Once was quite enough.";break;
    case Duck:
        line=ko?L"\uc774\ubd10\uc694, \uc9c4\uc815\ud574\uc694!":L"Steady on!";break;
    case Guard:
        line=who.aggression>=60?(ko?L"\uc5b4\ub514 \ud55c\ubc88 \ud574\ubcf4\uc2dc\uc8e0.":L"Go on, then."):
                                 (ko?L"\uc774\ub7f4 \ud544\uc694\ub294 \uc5c6\uc796\uc544\uc694.":L"There's no call for that.");break;
    case Offended:
        line=who.aggression>=60?(ko?L"\uc9c0\uae08 \ubb50 \ud558\uc2dc\ub294 \uac81\ub2c8\uae4c?":L"What was that for?"):
                                 (ko?L"\uc0ac\uacfc \ud55c\ub9c8\ub514\uba74 \ub420 \ud150\ub370\uc694.":L"A simple sorry would do.");break;
    case Accepted:
        line=who.warmth>=60?(ko?L"\uad1c\ucc2e\uc544\uc694. \uc800\ub3c4 \uc55e\uc744 \uc548 \ubd24\ub124\uc694.":L"No harm done. I should've looked too."):
                           (ko?L"\ub410\uc2b5\ub2c8\ub2e4. \ub2e4\uce5c \ub370\ub3c4 \uc5c6\uc73c\ub2c8.":L"Quite all right. Nothing broken.");
        break;
    case Rejected:
        line=ko?L"\uadf8 \ub9d0\uc744 \uc880 \ub354 \uc77c\ucc0d \ud558\uc2dc\uc9c0.":L"Bit late for that, isn't it?";break;
    case Disengage:
        line=ko?L"\uadf8\ub798\uc694. \uc774\ucbe4 \ud558\uc8e0.":L"Right. Let's leave it there.";break;
    default:return;
    }
    const wchar_t* title=ko?L"\ud589\uc778":L"Passer-by";
    if(d.id=="porter")title=ko?L"\uc9d0\uafbc":L"Porter";
    if(d.id=="constable")title=ko?L"\uc21c\uacbd":L"Constable";
    if(street::carriesTray(street::state().slots[i].oid))title=ko?L"\uc9d1\uc0ac":L"Butler";
    if(a!=Accepted && a!=Rejected){
        if(borough::record(i,borough::name(i),line))scene.silence=88;
        return;
    }
    set_wstr(g_ui.resident,48,(!d.name.empty() && !street::driver(i))?d.name:std::wstring(title));
    set_wstr(g_ui.ambient,192,line);
    ui_dirty();
    scene.line=66;scene.silence=116;scene.speaker=i;
}
void begin(uint8_t* lara) {
    auto& c=scene;
    ++c.clock;
    c.last=c.now;c.previous=c.valid;
    c.valid=street::state().ready && g_sess.level==0 && !g_scene.on && !g_run.on && !bike_riding() &&
            !menu_is_open() && !wheel_is_open() && (town_editing() || lara_free(lara));
    auto& world=street::state();
    std::memset(world.pedestrian,0,sizeof(world.pedestrian));
    if(c.valid && world.cabinBytes)for(size_t k=0;k<g_npc.size();++k){
        const int i=g_npc[k].item;
        if(street::person(i) && g_script.npcs[k].solid>0)world.pedestrian[i]=true;
    }
    if(c.valid)c.now=street_pose(lara);
    if(!c.previous)c.last=c.now;
    if(c.silence)--c.silence;
    if(c.line && (!c.valid || !--c.line || !spar_person(c.speaker) ||
       std::hypot(street_pose(item_at(c.speaker)).x-c.now.x,street_pose(item_at(c.speaker)).z-c.now.z)>2750)){
        c.line=0;c.speaker=-1;
        if(!life::live.owner || life::live.speaker<0)life::clear_caption();
    }
}
// Walk + interact is a truce only while stationary, looking at the person.
// Never use an apology to cancel a swing, a witness event or a pursuit.
int apology_target(uint8_t* lara) {
    const auto raw=raw_input_flags();
    if(!(raw&tr1::IN_SLOW) || (raw&0xc3f) || raw_input_axis(0) || raw_input_axis(1) ||
       !scene.valid || fight.busy || fight.swing.active() || fight.recoil>=0 ||
       !lara_still(lara) || at<int16_t>(tr1::lara_info(),tr1::INFO_GUN_STATUS))return -1;
    const auto a=street_pose(lara);
    int target=-1;
    float best=1300;
    for(size_t k=0;k<g_npc.size();++k){
        const auto& npc=g_npc[k];
        const int i=npc.item;
        if(npc.walking || npc.turning || !spar_person(i))continue;
        const auto& s=bodies[i];
        if(!s.personal.friction || s.personal.apology || s.attention.remaining ||
           s.reaction.move!=spar::Rest || s.mind.wind ||
           (s.mind.mood!=spar::Calm && s.mind.mood!=spar::Watch && s.mind.mood!=spar::Angry))continue;
        auto other=item_at(i);
        const auto b=street_pose(other);
        const float d=std::hypot(a.x-b.x,a.z-b.z);
        if(d>=best || std::fabs(a.y-b.y)>135 || street::relative(a,b.x,b.z).v<.60f*d ||
           !spar_clear(lara,other))continue;
        target=int(k);best=d;
    }
    return target;
}
bool apology(uint8_t* lara,bool act,std::wstring& prompt){
    int k=apology_target(lara);
    if(k<0)return false;
    const int i=g_npc[k].item;
    if(!act){
        prompt=!_wcsicmp(g_lang,L"ko")?L"\uc0ac\uacfc\ud558\uae30":L"Apologise";
        life::live.focus=i;
        return true;
    }
    auto& s=bodies[i];
    auto& m=s.personal;
    const auto who=traits(i,g_script.npcs[k]);
    const auto answer=m.apologise(who,s.mind.hits);
    if(answer==Accepted){
        if(!m.displaced && s.mind.mood!=spar::Calm){
            m.homeX=float(s.mind.x);m.homeZ=float(s.mind.z);m.displaced=true;
        }
        s.mind={};
        s.pace={};
    }
    if(s.mind.mood==spar::Calm){
        g_npc[k].gesture=-1;
        m.start(answer);
    }
    borough::journal::personal(i,answer==Accepted?neighbours::Forgiven:neighbours::Resented);
    if(life::live.owner){
        life::event(i,answer==Accepted?residents::ApologyAccepted:residents::ApologyRefused);
        life::live.actors[i].nextSpeech=life::live.ticks+225;
    }
    if(scene.line || life::live.owner)life::clear_caption();
    scene.line=scene.silence=0;scene.speaker=-1;
    say(k,answer,who);
    if(cfg_testing())log("street: %d apology %s",i,name(answer));
    return true;
}
bool step(size_t k,uint8_t* it,uint8_t* lara,float dx,float dz) {
    const auto p=street_pose(it);
    int x=int(std::lround(p.x+dx)),z=int(std::lround(p.z+dz));
    if(x==int(p.x) && z==int(p.z))return false;
    if(patrol_occupied(k,lara,x,z) || !patrol_clear(it,g_script.npcs[k],x,z))return false;
    return npc_move(it,g_npc[k].item,x,z);
}
void commotion(int source) {
    auto it=item_at(source);
    const auto pos=street_pose(it);
    for(size_t k=0;k<g_npc.size();++k){
        const auto& npc=g_npc[k];
        const int i=npc.item;
        if(i==source || npc.walking || npc.turning || !spar_person(i))continue;
        auto& s=bodies[i];
        if(s.mind.mood!=spar::Calm || s.attention.remaining || s.personal.quiet)continue;
        auto other=item_at(i);
        const auto b=street_pose(other);
        float d=std::hypot(b.x-pos.x,b.z-pos.z);
        if(d>3850 || std::fabs(b.y-pos.y)>310 || !spar_clear(it,other))continue;
        if(s.personal.overhear(traits(i,g_script.npcs[k]),i,d,pos.x,pos.z) && cfg_testing())
            log("street: %d turned toward %d after %d",i,source,s.personal.delay);
    }
}
void react(size_t k,Act a,const Approach& p,Profile who,street::Pose b) {
    auto& r=g_npc[k];
    int i=r.item;
    auto& m=bodies[i].personal;
    m.start(a);
    const auto& player=scene.now;
    m.side=std::fabs(p.lateral)>12?(p.lateral<0?-1:1):(i%2?1:-1);
    if(a==Yield && p.speed>0){
        m.dx=m.side*(player.z-scene.last.z)/p.speed;
        m.dz=m.side*(scene.last.x-player.x)/p.speed;
    }else if(p.distance>1){
        m.dx=(b.x-player.x)/p.distance;
        m.dz=(b.z-player.z)/p.distance;
    }
    if(a==Jostle || a==Warn)commotion(i);
    if(a!=Notice){
        r.route_moving=false;r.route_anim=0;r.gesture=-1;
        bodies[i].pace={};
        say(k,a,who);
    }
    if(cfg_testing())log("street: %d %s distance %.0f speed %.0f memory %d",i,name(a),p.distance,p.speed,m.friction);
}
// Look at a passer-by without interrupting a patrol or a greeting.
void glance(street::Frame& f,const street::Rig& rig,float look) {
    if(std::fabs(look)<.012f || rig.n!=f.n)return;
    const int j=rig.joint[13];
    if(!j || j>=rig.n)return;
    const auto turn=uint32_t(std::lround(look*512/street::pi))&1023u;
    f.rot[j]=street::encode(street::decode(turn<<10)*street::decode(f.rot[j]));
}
bool tick(size_t k,uint8_t* it,uint8_t* lara) {
    auto& r=g_npc[k];
    const auto& d=g_script.npcs[k];
    const int i=r.item;
    if(!street::person(i))return false;
    auto& s=bodies[i];
    auto& m=s.personal;
    const auto slot=street::state().slots[i];
    const int idle=r.base+(std::max)(0,d.anim_idle);
    if(!scene.valid || !spar_person(i) || r.walking || r.turning || s.mind.mood!=spar::Calm) {
        if(m.act!=None && at<int16_t>(it,tr1::ITEM_ANIM)==slot.anim)npc_set_anim(it,idle);
        m.interrupt();m.look=0;return false;
    }
    const auto b=street_pose(it),player=scene.now;
    const float dist=std::hypot(player.x-b.x,player.z-b.z);
    const bool visible=dist<1850 && std::fabs(player.y-b.y)<135 && spar_clear(it,lara);
    const bool target=fight.seq.locked==i && (fight.seq.weaving() || fight.seq.striking());
    const bool reaching=target || (fight.swing.active() && fight.swing.intended==i);
    const bool raised=fight.busy && fight.aim && street::relative(player,b.x,b.z).v>dist*.55f;
    const auto p=measure(player,scene.last,b,visible,raised,reaching);
    // Distant actors only need their timers, gaze decay and any return to work.
    if(dist>=1850 && !m.interest && !m.displaced && m.act==None){
        m.look*=.78f;
        m.sense(p,{},i);
        return false;
    }
    const auto who=traits(i,d);
    auto& yaw=at<int16_t>(it,tr1::ITEM_ROT_Y);
    const int16_t aim=yaw_to(player.x-b.x,player.z-b.z);
    float angle=float(int16_t(aim-yaw))*street::pi/32768;
    float face=p.visible && (p.facing || p.speed>20 || m.friction)?std::fmax(-.71f,std::fmin(.71f,angle)):0;
    if(m.interest && !m.delay && !target && !raised && !(visible && dist<580)){
        const auto aimAt=yaw_to(m.sourceX-b.x,m.sourceZ-b.z);
        face=std::fmax(-.82f,std::fmin(.82f,float(int16_t(aimAt-yaw))*street::pi/32768));
    }
    m.look+=(face-m.look)*.22f;
    auto a=m.sense(p,who,i);
    if(a!=None && (a!=Notice || r.gesture<0))react(k,a,p,who,b);
    if(m.act==None){
        if(m.displaced && !s.routine.active && dist>1240 && !r.route_moving && r.gesture<0) {
            if(!d.route.empty())m.displaced=false;
            else {
                s.mind={};s.mind.mood=spar::Return;s.mind.life=90;
                s.mind.x=int(m.homeX);s.mind.z=int(m.homeZ);s.mind.yaw=r.home_yaw;
                m.displaced=false;
            }
        }
        return false;
    }
    if(m.act==Notice) {
        if(++m.age>=m.span)m.interrupt();
        return false;
    }
    const auto& rig=street::state().rigs[slot.oid];
    street::Frame stand{};
    if(!read_pose(idle,-1,rig.n,stand)){m.interrupt();return false;}
    if(p.visible && m.act!=Yield)yaw=turn_toward(yaw,aim,0x580);
    const float distance=m.act==Yield?352.f:m.act==Jostle?138.f:m.act==Duck?144.f:
                         m.act==Uneasy?102.f:m.act==Remember?74.f:0.f;
    bool moved=false;
    const int duration=m.act==Yield?11:10;
    if(distance && m.age<duration && !target){
        const float stride=distance*(spar::ease((m.age+1.f)/duration)-spar::ease(float(m.age)/duration));
        moved=step(k,it,lara,m.dx*stride,m.dz*stride);
        if(!moved && !m.age && m.act==Yield){
            m.dx=-m.dx;m.dz=-m.dz;m.side=-m.side;
            moved=step(k,it,lara,m.dx*stride,m.dz*stride);
        }
        if(moved && !m.displaced){m.displaced=true;m.homeX=b.x;m.homeZ=b.z;}
    }
    const auto gesture=m.act==Yield?street::Sidestep:m.act==Jostle?street::Flinch:
        m.act==Duck?street::Shield:m.act==Warn?street::Protest:
        m.act==Guard?street::HandsUp:m.act==Rejected?street::Protest:
        m.act==Accepted?street::Nod:street::KeepBack;
    auto& out=s.body.out;
    street::gesturePose(out,stand,rig,gesture,(m.age+1.f)/m.span,m.side,street::carriesTray(slot.oid));
    if(moved) {
        const float t=(m.age+1.f)/duration;
        const int leg=(t<.5f)==(m.side<0)?1:4;
        const float lift=std::fabs(std::sin(2*street::pi*t));
        for(int j:{leg,leg+1}){
            int joint=rig.joint[j];
            const auto bend=uint32_t(std::lround((j==leg?48.f:-85.f)*lift))&1023u;
            out.rot[joint]=street::encode(street::decode(bend<<20)*street::decode(out.rot[joint]));
        }
    }
    update_body(it,i,s);
    if(++m.age>=m.span){m.interrupt();npc_set_anim(it,idle);}
    return true;
}
} // namespace social
