// Included once in quest.cpp. Sample the native clips after movement and
// contacts have been resolved. The renderer applies the result for one draw.
namespace performance {
struct Track {
    motion::Actor actor;
    float ankleHeight[2]{};
    int idle=-1;
    street::Frame raw{},visible{};
};
Track hero, residents[street::capacity];
street::Rig playerRig{}, wholeRig{};     // the second with her arms, for contact_ik.h
crowdpose::Layer among;
float landingSpeed=0;
int ticks=0,steps=0;
int follow=-1,viewTicks=0,viewX=-530,viewY=-485,viewZ=-1480;
struct Playclip {
    int  mode = 0; // 0=off, 1=mot, 2=pdp
    char name[64] = {};
    int  frame = 0;
    int  pdp_anim = -1;
};
Playclip playclip{};
double slip=0,corrected=0;
bool enabled=true;

void reset() {
    acting::lens()=1.f;
    acting::channel().clear();
    home_draw::clear();
    hero={};
    for (auto& r:residents) r=Track{};
    playerRig={};
    wholeRig={};
    among.reset();
    ticks=steps=viewTicks=0;
    playclip=Playclip{};
    slip=corrected=landingSpeed=0;
    home_draw::cache().heroDraws=home_draw::cache().peopleDraws=0;
    enabled=cfg_int(L"home",L"motion",1)!=0;
}
bool skeleton() {
    if (playerRig.n) return true;
    auto o=g_base+tr1::RVA_OBJECTS;
    auto bones=*reinterpret_cast<int32_t**>(g_base+tr1::RVA_BONES_PTR);
    if (!bones || at<int16_t>(o,tr1::OBJECT_NMESHES)!=15 || at<int>(o,tr1::OBJECT_BONE_INDEX)!=0) return false;
    street::Rig rig{};
    rig.n=15;
    for (int j=1;j<=6;++j) {
        auto b=bones+(j-1)*4;
        if (std::abs(b[1])>120 || b[2]<0 || b[2]>260 || std::abs(b[3])>120) return false;
        rig.joint[j]=uint8_t(j);
        rig.bones[j]={int16_t(j==4?0:j-1),int16_t(b[1]),int16_t(b[2]),int16_t(b[3])};
    }
    playerRig=rig;
    static const int8_t up[15]={-1,0,1,2,0,4,5,0,7,8,9,7,11,12,7};
    for (int j=1;j<15;++j) {
        auto b=bones+(j-1)*4;
        rig.bones[j]={int16_t(up[j]),int16_t(b[1]),int16_t(b[2]),int16_t(b[3])};
    }
    // Named as in contact_ik.h: the arms begin with her right one (meshes 8 to 10), the head comes last.
    for (int j=1;j<=6;++j) rig.joint[j]=uint8_t(j);
    for (int j=7;j<=12;++j) rig.joint[j]=uint8_t(j+1);
    rig.joint[13]=14;
    wholeRig=rig;
    return true;
}
bool sample(int anim,float offset,int n,street::Frame& out) {
    auto a=anim_at(anim);
    const int span=at<int16_t>(a,tr1::ANIM_FRAME_END)-at<int16_t>(a,tr1::ANIM_FIRST_FRAME);
    const int rate=a[8];
    if (!rate || span<0 || offset<0 || offset>=span+1.f || n<14 || n>27) return false;
    auto data=at<uint8_t*>(a,0);
    if (!data) return false;
    int key=int(offset)/rate;
    auto src=data+key*street::bytes(n);
    if (at<int16_t>(src,18)!=n) return false;
    std::memcpy(&out,src,street::bytes(n));
    float part=offset-key*rate;
    if (part>0 && (key+1)*rate<=span) {
        street::Frame next{};
        auto other=src+street::bytes(n);
        if (at<int16_t>(other,18)!=n) return false;
        std::memcpy(&next,other,street::bytes(n));
        street::blend(out,out,next,part/rate);
    }
    return true;
}
// Lara's own walk (anim 1), carried like a model's. The pelvis rides over
// the standing foot and its free side drops, the feet come in towards the
// line of travel, the chest lifts and the shoulders answer the hips.
void catwalk(street::Frame& f,float key) {
    auto adjust=[&](int joint,float pitch,float yaw,float roll){
        auto angle=[](float d){return uint32_t(int(std::lround(d*(1024.f/360.f))))&1023;};
        f.rot[joint]=street::encode(street::decode((angle(pitch)<<20)|(angle(yaw)<<10)|angle(roll))*
                                    street::decode(f.rot[joint]));
    };
    // 36 frames a cycle. The right foot is furthest forward at frame 20.
    const float t=(key-20.f)/36.f+.25f;
    const float s=std::sin(2*street::pi*t),c=std::cos(2*street::pi*t);
    f.root[0]=int16_t(f.root[0]-std::lround(10*c));
    adjust(0,0,-3*s,4*c);
    adjust(1,0,0,-2.5f);
    adjust(4,0,0,2.5f);
    adjust(7,2,3*s,-4*c);
}
void animate(Track& track,uint8_t* item,const street::Rig& rig,int index,int scratch,
             int idle,int mode,bool stride,bool feet,int spine,float landing=0) {
    auto& actor=track.actor;
    const bool player=index==home_draw::player;
    if (player) {
        static float seen[3];
        float all[3];
        city::rooms_carried(all);
        actor.carry({all[0]-seen[0],all[1]-seen[1],all[2]-seen[2]});
        std::copy(all,all+3,seen);
    }
    const int anim=at<int16_t>(item,tr1::ITEM_ANIM);
    if (anim<0 || anim>=spar::firstStyle+5 || idle<0 || idle>=1216) { actor.reset(); return; }
    if (idle!=track.idle) {
        street::Frame stand{};
        if (!sample(idle,0,rig.n,stand)) { actor.reset(); return; }
        for (int k=0;k<2;++k)
            track.ankleHeight[k]=street::ankle(rig,stand,k).y;
        track.idle=idle;
        actor.reset();
    }
    auto a=anim_at(anim);
    auto pose=street_pose(item);
    const int first=at<int16_t>(a,tr1::ANIM_FIRST_FRAME);
    int key=at<int16_t>(item,tr1::ITEM_FRAME)-first;
    float phase=float(key);
    if (stride) {
        float pace=std::fabs(at<int32_t>(a,12)/65536.f);
        phase=actor.stride(pose,mode,key,pace,at<int16_t>(a,tr1::ANIM_FRAME_END)-first+1);
    }
    if (player && (anim==0 || anim==1)) phase=(std::max)(0.f,phase-city::crowd_pose().lag);
    street::Frame frame{};
    if (!sample(anim,phase,rig.n,frame)) { actor.reset(); return; }
    if (player && anim==1 && rig.n==15) catwalk(frame,phase);
    auto floor=[&](street::V point) {
        int16_t room=at<int16_t>(item,tr1::ITEM_ROOM);
        int y=floor_at(int(std::lround(point.x)),int(pose.y)-256,int(std::lround(point.z)),&room);
        return y==tr1::NO_HEIGHT ? 1000.f : y-pose.y;
    };
    // Transitions are shorter in a contact move. Do not soften its actual impact.
    const bool test=player && feet && cfg_testing() && actor.continuous(pose);
    street::Frame raw=frame;
    auto before=actor.last;
    street::Frame old=track.visible;
    actor.pose(rig,frame,pose,mode,feet?5:3,spine,track.ankleHeight,feet,landing,floor);
    if (test && std::hypot(before.x-pose.x,before.z-pose.z)>3) {
        for (int leg=0;leg<2;++leg) if (actor.feet[leg].weight==1) {
            auto prev=motion::world(before,street::ankle(rig,old,leg));
            auto source=motion::world(before,street::ankle(rig,track.raw,leg));
            auto initial=motion::world(pose,street::ankle(rig,raw,leg));
            auto current=motion::world(pose,street::ankle(rig,frame,leg));
            slip+=std::hypot(initial.x-source.x,initial.z-source.z);
            corrected+=std::hypot(current.x-prev.x,current.z-prev.z);
            ++steps;
        }
    }
    const auto& press=city::crowd_guard();
    const int toolId=player?grip::tool().load(std::memory_order_relaxed):0;
    if(toolId && rig.n==15){
        street::Frame rest{};
        // Idle, sprint and guard have different lengths. Never sample guard using the gait's frame.
        const float breathe=.5f-.43f*std::cos(phase*.085f);
        if(sample(spar::first+spar::Guard,breathe*float(spar::length[spar::Guard]-1),15,rest))
            crowdpose::upper(frame,rest,toolId==2 || toolId==4?.69f:toolId==6?.59f:.78f,8,10);
    }
    if(player && press.kind>=0 && rig.n==15){
        const int move=press.held?spar::Guard:toolId?spar::Right:press.kind==0?spar::Right:press.kind==1?spar::Left:spar::Body;
        const float at_=press.held?float(press.age%48):float(press.age)*float(spar::length[move]-1)/14;
        street::Frame take{};
        if(sample(spar::first+move,at_,15,take)) {
            const float mix=press.held?.95f:(std::min)(1.f,float((std::min)(press.age+1,15-press.age))*.35f);
            crowdpose::upper(frame,take,mix);
            if(toolId && !press.held) street::tool_stroke(wholeRig,frame,toolId,press.age,press.kind);
        }
        among.reset();
    }else if(player && fight.swing.active()){
        street::Frame upper{};
        if(sample(spar::first+fight.swing.move,float(fight.swing.age),15,upper))
            fight.swing.overlay(frame,upper);
        among.reset();
    }else if(player){
        if(feet && wholeRig.n==15)among.lay(frame,wholeRig,pose,anim,phase);
        brawl::Reach r; // BRAWL
        if(brawl::reach(r) && r.slap>=0) {
            street::Frame slap{};
            if(sample(spar::first+spar::SlapRight,float(r.slap),15,slap))
                crowdpose::upper(frame,slap,r.weight);
        }else if(r.weight>0)city_hands(frame,wholeRig,pose,r);
        if(r.weight>0 && (r.slap>=0 || r.kind==brawl::Push || r.kind==brawl::Kind) && wholeRig.n==15) {
            const int j=r.kind==brawl::Kind?12:9;
            const auto w=motionkit::joint(frame,wholeRig,j);
            const auto t=w+street::unit(w-motionkit::joint(frame,wholeRig,j-1))*39.f;
            const float sn=std::sin(pose.yaw),cs=std::cos(pose.yaw);
            brawl::palm_at(pose.x-city::kX*1024.f+cs*t.x+sn*t.z,2560-pose.y-t.y,pose.z-city::kZ*1024.f+cs*t.z-sn*t.x);
        }
    }else if(!player && !bodies[index].routine.active && bodies[index].mind.mood==spar::Calm && !bodies[index].attention.remaining)
        social::glance(frame,rig,bodies[index].personal.look);
    if(player)city_flinch(frame); // BRAWL
    track.raw=raw;
    track.visible=frame;
    const bool guard=player && (press.kind>=0 || fight.swing.active() || anim>=spar::first);     // (her hands stay where they guard and hit)
    home_draw::stage(index,item,scratch,frame,guard?(anim==1409?0.f:1.f):-1.f,0,!guard);   // 1409: a blow has hit her (spar_recoil), she closes
}
bool moving_clip(uint8_t* lara) {
    const int anim=at<int16_t>(lara,tr1::ITEM_ANIM);
    return enabled && street::state().cabinBytes && anim>=0 && anim<200 &&
        poses::bank().find(0,"recoil.jab") && skeleton();
}
// The seat is a visual performance at a fixed story mark, with the feet
// planted in model space. A camera can follow the neck without chasing the
// smaller rotations of the eyes, chin or head.
street::V neckDelta{};
int setTalk=-1;
bool lounge(uint8_t* actor,street::Frame& f,const acting::Pose& pose){
    const int ti=g_scene.on?g_scene.talk:g_run.on?g_run.talk:-1;
    if(ti<0 || size_t(ti)>=g_script.talks.size() || !story::state().inHome ||
       !stage_set::now().on)return false;
    // To the seat, as her own frame has it: right and ahead.
    const auto& seat=stage_set::now();
    float dx=0,dz=0;
    seat.own(seat.x-at<int32_t>(actor,tr1::ITEM_POS_X),seat.z-at<int32_t>(actor,tr1::ITEM_POS_Z),
             at<int16_t>(actor,tr1::ITEM_ROT_Y)*street::pi/32768,dx,dz);
    dz-=36;                                 // she leans back into the cushion, behind her mark
    const auto& id=g_script.talks[ti].id;
    const StageCue* c=cinema_cue();
    if(c && c->body!="sit" && c->body!="listen" && c->body!="chin" && c->body!="palm" &&
       c->body!="cheque" && c->body!="unfold" && c->body!="rise")return false;
    const bool bill=id=="appointment", call=id=="hill_call", aside=id=="weighing_up";
    const bool approach=id=="take_counter" && !g_scene.on && at<int16_t>(actor,tr1::ITEM_ANIM)==103;
    if(!approach && ((!bill && !call && !aside) || !g_scene.on ||
                     std::fabs(dx)>300 || std::fabs(dz)>300))return false;
    const auto& bank=poses::bank();
    auto sit=bank.find(0,"inn.sit"),listen=bank.find(0,"inn.listen"),palm=bank.find(0,"inn.palm"),
         chin=bank.find(0,"inn.chin"),breath=bank.find(0,"inn.breath");
    if(!sit || !listen || !palm || !chin || !breath)return false;
    const auto now=GetTickCount64();
    if(approach){
        // During the last turn, transfer weight and glance towards the counter.
        const float t=float(now-g_go.start_ms)*.0038f;
        f=sit->sample(4.f+2.f*std::sin(t));
        const auto glance=street::decode((uint32_t(int(24.f*std::cos(t*.65f)))&1023)<<10);
        f.rot[14]=street::encode(glance*street::decode(f.rot[14]));
        return f.n==15;
    }
    const int line=g_scene.line;
    const float ms=line>=0?float(line_clock(now)):0.f;
    const float key=12.f*acting::unit((pose.lean+3.f)/9.f);
    const float inhale=.5f+.5f*std::sin(float(now%4200)*.001496f);
    const float raise=c ? float(c->body=="palm") : call && line==1?acting::ease((ms-2670)/540.f)*acting::ease((4630-ms)/1010.f):0;
    // Unfold from a hand at the chin into the listening pose on the actor's
    // weight shift. Pauses, different takes and frame previews share this cue.
    const float chinWeight=c && c->body=="unfold" ? 1.f-acting::ease((pose.lean+2.f)/5.f)
                                                  : float(c && c->body=="chin");
    const float reflect=c ? chinWeight : call && line==6?acting::ease(ms/950.f)*acting::ease((3490-ms)/960.f):
                        aside && line==0?acting::ease(ms/1300.f):0;
    // blend writes only the root and angles. Keep the source frame's joint count and bounds.
    f=listen->sample(key);
    street::blend(f,f,breath->sample(key),inhale);
    const float drawTime=c?float(shot_clock(int(ms)))*.36f:ms;
    if(c ? c->body=="cheque" && drawTime<2760 : call && line==1 && ms<2760){
        if(const auto clip=bank.find(0,"inn.cheque"))
            street::blend(f,f,clip->sample(drawTime*.03f),acting::ease((2760-drawTime)/530.f));
    }
    if(raise>0)street::blend(f,f,palm->sample(key),raise);
    if(reflect>0)street::blend(f,f,chin->sample(key),reflect);
    if(c){
        if(c->body=="sit")f=sit->sample((ms-c->duration+2320.f)*.022f);
        if(c->body=="rise")f=sit->sample(44.f-44.f*acting::unit(ms/1720.f));
    }else if(bill && line==0 && now-g_scene.start_ms<1500){
        f=sit->sample(float(now-g_scene.start_ms)*.030f);
    }else if(aside && line==1){
        const float shift=acting::unit(ms/500.f);
        street::blend(f,f,listen->at(12),acting::ease(shift));
        if(ms>500.f)street::blend(f,f,sit->sample(44.f-42.f*acting::unit((ms-500.f)/1410.f)),
                                    acting::ease((ms-500.f)/380.f));
    }
    if(f.n!=15)return false;
    // Walking can finish anywhere within a step of the mark. Ease onto the same
    // cushion from either aisle. The game retains the actual item position.
    float lock=bill && line==0 ? acting::ease(float(now-g_scene.start_ms)/1210.f) : 1.f;
    if(c)lock=1.f;
    else if(aside && line==1)lock*=1.f-acting::ease((ms-600.f)/1280.f);
    f.root[0]+=int16_t(std::lround(dx*lock));
    f.root[2]+=int16_t(std::lround(dz*lock));
    if(line>=0){
        auto bones=*reinterpret_cast<int32_t**>(g_base+tr1::RVA_BONES_PTR);
        if(bones){
            auto offset=[&](int i){auto b=bones+4*(i-1);return street::V{float(b[1]),float(b[2]),float(b[3])};};
            street::V root{float(f.root[0]),float(f.root[1]),float(f.root[2])};
            neckDelta=root+street::decode(f.rot[0])*(offset(7)+street::decode(f.rot[7])*offset(14))-street::V{-8,-684,-20};
            setTalk=ti;
        }
    }
    return true;
}
// Both sides of a conversation sample the same line clock. The resident
// uses its dedicated two-key slot until end_talk restores the previous pose.
bool paired(uint8_t* actor,street::Frame& f) {
    if(!g_scene.on || g_scene.npc<0 || size_t(g_scene.npc)>=g_npc.size())return false;
    const auto& t=g_script.talks[g_scene.talk];
    if(g_scene.line<0 || size_t(g_scene.line)>=t.lines.size())return false;
    const int i=g_npc[g_scene.npc].item;
    if(!street::person(i))return false;
    auto item=item_at(i);
    const auto& slot=street::state().slots[i];
    if(at<int16_t>(item,tr1::ITEM_OBJECT)!=slot.oid || slot.oid!=g_script.npcs[g_scene.npc].object)return false;
    const bool pair=!t.performance.empty();
    if(!pair && (g_npc[g_scene.npc].gesture>=0 || g_npc[g_scene.npc].walking || bodies[i].down))return false;
    const bool speaking=t.lines[g_scene.line].speaker==g_script.npcs[g_scene.npc].id;
    const std::string key=pair?t.performance+"."+std::to_string(g_scene.line+1):
                               speaking?"daily.chat":"daily.listen";
    auto& bank=poses::bank();
    auto lead=bank.find(0,key.c_str()), peer=bank.find(slot.oid,key.c_str());
    if(!peer || (pair && (!lead || lead->size()!=peer->size())))return false;
    float frame=.030f*line_clock(GetTickCount64());
    if(!pair && !peer->loop && peer->size()>1){
        const float span=float(peer->size()-1);
        frame=span-std::fabs(std::fmod(frame,span*2)-span);
    }
    auto friendPose=peer->sample(frame);
    if(pair)f=lead->sample(frame);
    if((pair && f.n!=15) || friendPose.n!=street::state().rigs[slot.oid].n ||
       friendPose.n<14 || friendPose.n>27 || slot.anim<1228 || slot.anim>=1396)return false;
    auto a=anim_at(slot.anim);
    auto data=at<uint8_t*>(a,0);
    if(!data || a[8]!=1 || at<int16_t>(a,tr1::ANIM_FIRST_FRAME) || at<int16_t>(a,tr1::ANIM_FRAME_END) ||
       at<int16_t>(data,18)!=friendPose.n)return false;
    const int n=street::bytes(friendPose.n);
    if(g_scene.posed<0){
        g_scene.posed=i;
        g_scene.scratch=slot.anim;
        g_scene.saved_anim=at<int16_t>(item,tr1::ITEM_ANIM);
        g_scene.saved_key=at<int16_t>(item,tr1::ITEM_FRAME);
        g_scene.bytes=2*n;
        std::memcpy(g_scene.saved_pose,data,2*n);
    }
    if(g_scene.posed!=i || slot.anim!=g_scene.scratch || g_scene.bytes!=2*n)return false;
    std::memcpy(data,&friendPose,n);
    std::memcpy(data+n,&friendPose,n);
    npc_set_anim(item,slot.anim);
    if(cfg_testing()){
        static int last=-1;
        int tag=g_scene.talk*1000+g_scene.line;
        if(last!=tag){
            auto p=street_pose(actor), q=street_pose(item);
            log("Home: paired %s rig %d frames %d gap %.0f",key.c_str(),int(slot.oid),peer->size(),std::hypot(q.x-p.x,q.z-p.z));
            last=tag;
        }
    }
    return pair;
}
// Offsets are composed on the actual gesture, including its hand placement.
// Only the staged frame moves. The game keeps the collision and animation clock.
void dialogue(uint8_t* actor,int anim,const acting::Pose& pose) {
    street::Frame f{};
    const auto* setup=cinema_cue();
    const int elapsedLine=line_clock(GetTickCount64());
    const bool approach=setup && setup->body=="sit" && elapsedLine<setup->duration-2320;
    const bool seated=!approach && (paired(actor,f) || lounge(actor,f,pose));
    bool staged=false, idle=!seated && anim==103;   // idle: she stands and does nothing, her arms hang (posture.h)
    if(auto c=cinema_cue()){
        const int localMs=line_clock(GetTickCount64());
        const int elapsed=shot_clock(localMs);
        const auto& bank=poses::bank();
        if(!seated){
            const std::string key=approach || c->body=="welcome" || c->body=="guide" || c->body=="stride"?"stage.poise":"stage."+c->body;
            const bool move=g_scene.walk.on;
            const auto clip=bank.find(0,move?lara_walk::kNames[g_scene.walk.now.clip]:key.c_str());
            const float phase=(clip && c->role=="greet" && c->body=="greet")?c->phase(localMs)*(clip->size()-1):
                              (c->body=="lift" ? (std::max)(470,localMs-c->duration+1600):       // from the first her hand is on it
                               c->body=="hook" ? localMs:elapsed)*.030f;
            // Her walk is taken as it is: mixing two frames rounds them once more, and she trembles.
            if(clip){f=move?clip->at(g_scene.walk.now.frame):clip->sample(phase);staged=f.n==15;idle=!move && key=="stage.poise";}
        }
    }
    if(!staged && !seated && anim==103){
        if(const auto clip=poses::bank().find(0,phone::speaking()?"stage.phone":"stage.poise")){
            float time=g_scene.on?float(GetTickCount64()-g_scene.start_ms):float(GetTickCount64()%100000);
            f=clip->sample(.03f*time);
            staged=f.n==15;
            idle=!phone::speaking();
        }
    }
    if(!staged && !seated && anim!=103 && !lara_gesturing(actor))return;
    const int local=at<int16_t>(actor,tr1::ITEM_FRAME)-at<int16_t>(anim_at(anim),tr1::ANIM_FIRST_FRAME);
    if (!staged && !seated && !sample(anim,float(local),15,f)) return;
    auto turn=[&](int joint,float pitch,float yaw,float roll){
        auto angle=[](float d) {return uint32_t(int(std::lround(d*(1024.f/360.f))))&1023;};
        const auto adjust=street::decode((angle(pitch)<<20)|(angle(yaw)<<10)|angle(roll));
        f.rot[joint]=street::encode(adjust*street::decode(f.rot[joint]));
    };
    // A turn on the spot. Small shuffling steps from Lara's own turn cycle
    // carry the hips; the chest and head are already looking at the goal.
    if (staged && !seated && g_scene.on) {
        if (g_scene.turnWeight>0) {
            const int id=g_scene.turnRight?12:13;
            auto a=anim_at(id);
            const int span=at<int16_t>(a,tr1::ANIM_FRAME_END)-at<int16_t>(a,tr1::ANIM_FIRST_FRAME);
            street::Frame legs{};
            if (span>0 && sample(id,std::fmod(g_scene.turnStep/110.f*(span+1),float(span)),15,legs)) {
                street::Frame mixed=f;
                street::blend(mixed,f,legs,g_scene.turnWeight);
                for (int j=1;j<=6;++j) f.rot[j]=mixed.rot[j];
            }
        }
        if (g_scene.turnLead!=0) {
            const float lead=std::fmax(-80.f,std::fmin(80.f,g_scene.turnLead));
            const float chest=std::fmax(-28.f,std::fmin(28.f,lead*.35f));
            turn(7,0,chest,0);
            turn(14,0,lead-chest,0);
        }
    }
    // Positive local pitch lifts the eyes. Balance a forward bend at the neck.
    if (!seated && (!setup || setup->body!="ink")) turn(7,-pose.lean,pose.shoulder,-pose.tilt*.31f);
    turn(14,(seated?0.f:pose.lean)+pose.nod,pose.turn-(seated?0.f:pose.shoulder),pose.tilt);
    // Settle the hand below the speaking mouth at the apex of the thinking gesture.
    if (!seated && anim==163 && gesture_anim(g_script.lara_gestures,"think")==anim) {
        const int span=at<int16_t>(anim_at(anim),tr1::ANIM_FRAME_END)-at<int16_t>(anim_at(anim),tr1::ANIM_FIRST_FRAME);
        const float t=acting::ease((local-6)/21.f)*acting::ease((span-local-12)/25.f);
        turn(8,-14.f*t,6.f*t,0);
    }
    home_draw::stage(home_draw::player,actor,1409,f,staged && g_scene.walk.on ? posture::kWalks : 1.f,float(idle));
}
void tick(uint8_t* lara) {
    home_draw::clear();
    setTalk=-1;
    if (film_live::directs(lara)) return;
    acting::Pose expression{};
    const bool event=g_scene.on || g_run.on;
    const bool directed=(enabled || event) && line_pose(expression);
    if (directed) acting::channel().publish(expression);
    else acting::channel().clear();
    if (viewTicks) --viewTicks;
    if (playclip.mode != 0 && cfg_testing() && g_sess.level == 0 && lara) {
        if (playclip.mode == 1) {
            const poses::Clip* c = poses::bank().find(0, playclip.name);
            if (c && c->size() > 0) {
                const int fi = (playclip.frame < 0) ? 0 : ((playclip.frame >= c->size()) ? (c->size() - 1) : playclip.frame);
                home_draw::stage(home_draw::player, lara, 1409, c->at(fi), 1, float(!std::strcmp(playclip.name, "stage.poise")));
                ++playclip.frame;
                if (playclip.frame >= c->size()) {
                    if (c->loop) playclip.frame = 0;
                    else playclip = Playclip{};
                }
            } else {
                veh_rt::LaraRiderFrame cf{};
                int ccount = 0;
                bool cloop = false;
                if (veh_rt::find_car_clip_frame(playclip.name, playclip.frame, cf, &ccount, &cloop) && ccount > 0) {
                    street::Frame sf{};
                    std::memcpy(&sf, &cf, sizeof(cf));
                    home_draw::stage(home_draw::player, lara, 1409, sf);
                    ++playclip.frame;
                    if (playclip.frame >= ccount) {
                        if (cloop) playclip.frame = 0;
                        else playclip = Playclip{};
                    }
                } else {
                    playclip = Playclip{};
                }
            }
        } else if (playclip.mode == 2) {
            if (at<int16_t>(lara, tr1::ITEM_ANIM) != playclip.pdp_anim) {
                playclip = Playclip{};
            }
        }
    }
    if ((!enabled && !event) || !street::state().ready || !street::state().sparring || g_sess.level!=0 ||
        !poses::bank().find(0,"recoil.jab")) return;
    const auto p=street_pose(lara);
    const bool free=!g_scene.on && !g_run.on && !bike_riding() && !menu_is_open() && !wheel_is_open();
    int anim=at<int16_t>(lara,tr1::ITEM_ANIM);
    if (directed || event) dialogue(lara,anim,expression);
    if (directed && cfg_testing() && !cinema_cue() && stage_set::near_(p.x,p.z,16000)) {
        static int last=-1;
        int key=g_scene.talk*100+g_scene.line;
        if(setTalk<0 || !home_draw::cache().sample[home_draw::player].item)log("Home: seat missing %d",key);
        else if(key!=last)log("Home: seat active %d (neck %.1f %.1f %.1f)",key,neckDelta.x,neckDelta.y,neckDelta.z);
        last=key;
    }
    const bool spar=(anim>=spar::first && anim<spar::first+spar::Count) || spar::styled(anim);
    const bool walking=anim>=0 && anim<200 && !lara_gesturing(lara);
    if (playclip.mode == 0 && free && (walking || spar || anim==1409) && lara_free(lara) &&
        !at<int16_t>(tr1::lara_info(),tr1::INFO_GUN_STATUS) && skeleton()) {
        animate(hero,lara,playerRig,home_draw::player,1409,103,anim,false,walking,7,landingSpeed);
        if (landingSpeed>0 && cfg_testing()) log("motion: landing %.0f",landingSpeed);
        landingSpeed=0;
    } else {
        hero.actor.reset();
        if (free && (at<uint16_t>(lara,tr1::ITEM_FLAGS)&tr1::ITEM_AIRBORNE))
            landingSpeed=std::fmax(0.f,float(at<int16_t>(lara,tr1::ITEM_FALL_SPEED)));
        else if (!free || at<int16_t>(tr1::lara_info(),tr1::INFO_WATER_STATUS)) landingSpeed=0;
    }
    for (size_t k=0;k<g_npc.size();++k) {
        auto& r=g_npc[k];
        int i=r.item;
        if (!street::person(i)) continue;
        auto& track=residents[i];
        auto& s=bodies[i];
        auto item=item_at(i);
        const auto slot=street::state().slots[i];
        const auto q=street_pose(item);
        if (!free || s.down || r.gesture>=0 || r.walking || r.turning ||
            std::fabs(q.x-p.x)>9800 || std::fabs(q.z-p.z)>9800 || std::fabs(q.y-p.y)>3800 ||
            at<int16_t>(item,tr1::ITEM_OBJECT)!=slot.oid) {
            if (track.actor.live) track.actor.reset();
            continue;
        }
        int a=at<int16_t>(item,tr1::ITEM_ANIM);
        const bool custom=a==slot.anim;
        if (!custom && (a<0 || a>=1216)) continue;
        const auto& rig=street::state().rigs[slot.oid];
        const auto& d=g_script.npcs[k];
        const bool walk=!custom && r.route_moving && r.route_anim==2;
        int tag=a;
        if (custom) tag=2000+int(s.mind.mood)*32+(s.reaction.move!=spar::Rest?16+int(s.reaction.move):
                       s.mind.wind?1+s.mind.choice:0);
        const auto* task=daily::find(s.routine.active);
        const bool seated=task && task->context==daily::Seat && !s.routine.approaching;
        const bool ground=!custom || (!seated && s.reaction.move==spar::Rest && !s.mind.wind);
        animate(track,item,rig,i,slot.anim,r.base+(std::max)(0,d.anim_idle),tag,walk,ground,0);
    }
    if (cfg_testing() && ++ticks%90==0) {
        const auto& c=home_draw::cache();
        log("motion: draws %u player %u residents, planted %d drift %.2f -> %.2f, anim %d",
            c.heroDraws,c.peopleDraws,steps,steps?slip/steps:0.,steps?corrected/steps:0.,anim);
    }
}
}
